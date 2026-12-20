/**
 * 实现了默认密码 123456、
 * 按键音反馈、* 清空、# 确认、
 * 3 秒自动上锁、5 秒无操作超时清空，
 * 以及心跳灯 500ms 闪烁：
 * 连续输错3次，锁定
 * 锁定期间防输入：在30秒内输入正确密码123456#，继电器保持断开，串口打印剩余秒数。
 * 自动解锁与恢复：30秒到期后串口打印：[LOCKOUT] Released -> IDLE, 此时可正常开锁
 * 计数清零： 先输错 2 次，再输对 1 次，再输错 1 次，串口应重新显示（1/3）而不是直接锁定
 */

#include "app_door.h"
#include "bsp_keypad.h"
#include "bsp_actuator.h"
#include "main.h"
#include "stm32f1xx_hal.h"

#include <stdint.h>
#include <string.h>
#include <stdio.h>

/* ============= 参数配置 （按需修改） =========== */
#define DOOR_DEFAULT_PWD        "123456"
#define DOOR_PWD_MAX_LEN        8U
#define DOOR_UNLOCK_MS          3000U   /* 开锁保持3秒 */
#define DOOR_INPUT_TIMEOUT_MS   5000U   /* 5秒不按键 自动清空返回待机 */
#define DOOR_HEARTBEAT_MS       500U    /* 心跳灯翻转周期 */

#define DOOR_ERROR_MS           800U    /* 单次错误提示持续 800ms */
#define DOOR_MAX_FAIL_COUNT     3U      /* 允许连续输错的最大次数 */
#define DOOR_LOCKOUT_MS         30000U  /* 锁定 30 秒 */
   

/* ============= 内部状态变量 ============== */
static DoorState_t s_state = DOOR_STATE_IDLE;
static char        s_input_buf[DOOR_PWD_MAX_LEN + 1];
static uint8_t     s_input_len = 0;

static uint32_t    s_state_tick = 0;        /* 当前状态起始时间戳 */
static uint32_t    s_last_key_tick = 0;     /* 最后一次按键时间戳 */
static uint32_t    s_heartbeat_tick = 0;    /* 心跳灯时间戳 */
static uint32_t    s_beep_end_tick = 0;     /* 非阻塞蜂鸣结束时间戳 */

static uint8_t      s_beep_active = 0;      /* 1: 正在响，0: 已关闭 */

static uint8_t      s_fail_count = 0;       /* 连续输错次数 */

/* 内部辅助： 触发一次指定时长的非阻塞蜂鸣 */
static void buzzer_beep(uint32_t duration_ms)
{
    BSP_Buzzer_Set(1);
    s_beep_end_tick = HAL_GetTick() + duration_ms;
    s_beep_active = 1;
}

/* 内部辅助：清空输入缓冲 */
static void clear_input(void)
{
    memset(s_input_buf, 0, sizeof(s_input_buf));
    s_input_len = 0;
}

/* 内部辅助：切换状态并记录时间 */
static void enter_state(DoorState_t next_state)
{
    s_state = next_state;
    s_state_tick = HAL_GetTick();
}

void App_Door_Init(void)
{
    clear_input();
    BSP_Lock_Set(0);            /* 上电默认上锁 */
    BSP_Buzzer_Set(0);              /* 上电关闭蜂鸣器 */
    s_state = DOOR_STATE_IDLE;
    s_heartbeat_tick = HAL_GetTick();
    s_beep_active = 0;
}

/*
 * 上电后 PE0 心跳灯应每 0.5 秒翻转一次，继电器断开。
 * 输入 123456# → 蜂鸣器响一声，继电器吸合开锁，3 秒后自动断开上锁。
 * 输入错误密码 + # → 蜂鸣器长鸣一声，继电器不动作，随后恢复待机。
 */
void App_Door_Task(void)
{
    uint32_t now = HAL_GetTick();

    /* 1. 后台任务： 心跳灯 PE0 闪烁 */
    if(now - s_heartbeat_tick >= DOOR_HEARTBEAT_MS) 
    {
        s_heartbeat_tick = now;
        BSP_LED_Toggle();
    }

    /* 2. 后台任务： 到点自动关闭蜂鸣器 （使用 s_beep_active 避免 tick 溢出问题  */
    if(s_beep_active && (int32_t)(now - s_beep_end_tick) >= 0)
    {
        BSP_Buzzer_Set(0);
        s_beep_active = 0;
    }

    /* 3. 读取按键（无按键返回 0 或 '\0'） */
    char key = BSP_Keypad_Scan();
    
    /* 4. 状态机主体 */
    switch(s_state) 
    {
        case DOOR_STATE_IDLE:
            if(key != 0)
            {
                if(key >= '0' && key <= '9')
                {
                    clear_input();
                    s_input_buf[s_input_len++] = key;
                    printf("[DOOR] Key pressed: %c\r\n", key);
                    s_last_key_tick = now;
                    buzzer_beep(50);
                    enter_state(DOOR_STATE_INPUT);
                } else if (key == '*')
                {
                    clear_input();
                    printf("[DOOR] Key pressed: %c\r\n", key);
                    buzzer_beep(50);
                }
            }
            break;

        case DOOR_STATE_INPUT:
            /* 超时无人操作， 回到待机 */
            if(now - s_last_key_tick >= DOOR_INPUT_TIMEOUT_MS)
            {
                clear_input();
                printf("[DOOR] Input timeout -> IDLE\r\n");
                enter_state(DOOR_STATE_IDLE);
                break;
            }

            if(key != 0)
            {
                s_last_key_tick = now;

                if(key >= '0' && key <= '9')
                {
                    if(s_input_len < DOOR_PWD_MAX_LEN)
                    {
                        s_input_buf[s_input_len++] = key;
                        printf("[DOOR] Key pressed: %c\r\n", key);
                        buzzer_beep(50);
                    }
                } else if(key == '*')
                {
                    /* 清空并返回待机 */
                    clear_input();
                    printf("[DOOR] Cleared -> IDLE\r\n");
                    buzzer_beep(100);
                    enter_state(DOOR_STATE_IDLE);
                } else if(key == '#')
                {
                    printf("[DOOR] Key pressed: #r\n");
                    /* 确认并校验密码 */
                    s_input_buf[s_input_len] = '\0';

                    if(strcmp(s_input_buf, DOOR_DEFAULT_PWD) == 0)
                    {
                        s_fail_count = 0;           /* 校验成功， 错误计数清零 */
                        BSP_Lock_Set(1);    /* 吸合继电器 K2 (PA1), 开锁 */
                        buzzer_beep(200);
                        printf("[AUTH] Password OK -> UNLOCKED\r\n");
                        enter_state(DOOR_STATE_UNLOCKED);
                    } else 
                    {
                        s_fail_count++;
                        if(s_fail_count >= DOOR_MAX_FAIL_COUNT)
                        {
                            buzzer_beep(1000);   /* 长鸣 1 秒提示进入锁定 */
                            printf("[LOCKOUT] Too many errors (%u/%u), locked for %lus\r\n", \
                                s_fail_count, DOOR_MAX_FAIL_COUNT, \
                                (unsigned long)(DOOR_LOCKOUT_MS / 1000U));
                            enter_state(DOOR_STATE_ERROR);
                        }else
                        {
                            buzzer_beep(600);   /* 长鸣 600 毫秒提示错误 */
                            printf("[AUTH] Wrong password (%u/%u)\r\n",
                                s_fail_count, DOOR_MAX_FAIL_COUNT);
                            enter_state(DOOR_STATE_ERROR);
                        }
                    }
                    clear_input();
                }
            }
            break;

        case DOOR_STATE_UNLOCKED:
            /* 开锁时间到， 自动上锁 */
            if (now - s_state_tick >= DOOR_UNLOCK_MS)
            {
                BSP_Lock_Set(0);
                printf("[DOOR] Auto locked -> IDLE\r\n");
                enter_state(DOOR_STATE_IDLE);
            }
            break;

        case DOOR_STATE_ERROR:
            /* 报警提示持续 800ms 后恢复待机 */
            if(now -s_state_tick >= DOOR_ERROR_MS)
            {
                enter_state(DOOR_STATE_IDLE);
            }
            break;

        case DOOR_STATE_LOCKOUT:
            /* 锁定倒计时结束，自动解除锁定 */
            if(now - s_state_tick >= DOOR_LOCKOUT_MS)
            {
                s_fail_count = 0;
                printf("[LOCKOUT] Release -> IDLE\r\n");
                buzzer_beep(100);
                enter_state(DOOR_STATE_IDLE);
            }
            else if(key != 0)
            {
                /* 锁定期间忽略输入， 仅打印剩余秒数 */
                uint32_t remain_s = (DOOR_LOCKOUT_MS - (now - s_state_tick) + 999U) / 1000U;
                printf("[LOCKOUT] Ignored, %lus remaining\r\n", (unsigned long)remain_s);
            }
            break;

        default:
            enter_state(DOOR_STATE_IDLE);
            break;
    }
}