/**
 * 实现了默认密码 123456、
 * 按键音反馈、* 清空、# 确认、
 * 3 秒自动上锁、5 秒无操作超时清空，
 * 以及心跳灯 500ms 闪烁：
 */

#include "app_door.h"
#include "bsp_keypad.h"
#include "bsp_actuator.h"
#include "main.h"
#include "stm32f1xx_hal.h"

#include <stdint.h>
#include <string.h>
#include <sys/_intsup.h>
#include <stdio.h>

/* ============= 参数配置 （按需修改） =========== */
#define DOOR_DEFAULT_PWD       "123456"
#define DOOR_PWD_MAX_LEN       8U
#define DOOR_UNLOCK_MS         3000U   /* 开锁保持3秒 */
#define DOOR_INPUT_TIMEOUT_MS  5000U   /* 5秒不按键 自动清空返回待机 */
#define DOOR_HEADTBEAT_MS      500U    /* 心跳灯翻转周期 */

/* ============= 内部状态变量 ============== */
static DoorState_t s_state = DOOR_STATE_IDLE;
static char        s_input_buf[DOOR_PWD_MAX_LEN + 1];
static uint8_t     s_input_len = 0;

static uint32_t    s_state_tick = 0;       /* 当前状态起始时间戳 */
static uint32_t    s_last_key_tick = 0;    /* 最后一次按键时间戳 */
static uint32_t    s_heartbeat_tick = 0;   /* 心跳灯时间戳 */
static uint32_t    s_beep_end_tick = 0;    /* 非阻塞蜂鸣结束时间戳 */

static uint8_t  s_beep_active = 0;   /* 1: 正在响，0: 已关闭 */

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
    if(now - s_heartbeat_tick >= DOOR_HEADTBEAT_MS) 
    {
        s_heartbeat_tick = now;
        BSP_LED_Toggle();
    }

    /* 2. 后台任务： 到点自动关闭蜂鸣器 */
    if(s_beep_end_tick != 0 && (int32_t)(now - s_beep_end_tick) >= 0)
    {
        BSP_Buzzer_Set(0);
        s_beep_end_tick = 0;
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
                    printf("[DOOR] Key pressed: %c\r\n", key);
                    buzzer_beep(100);
                    enter_state(DOOR_STATE_IDLE);
                } else if(key == '#')
                {
                    printf("[DOOR] Key pressed: %c\r\n", key);
                    /* 确认并校验密码 */
                    s_input_buf[s_input_len] = '\0';
                    if(strcmp(s_input_buf, DOOR_DEFAULT_PWD) == 0)
                    {
                        BSP_Lock_Set(1);    /* 吸合继电器开锁 */
                        buzzer_beep(200);
                        enter_state(DOOR_STATE_UNLOCKED);
                    } else 
                    {
                        buzzer_beep(600);   /* 长鸣提示错误 */
                        enter_state(DOOR_STATE_ERROR);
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
                enter_state(DOOR_STATE_IDLE);
            }
            break;

        case DOOR_STATE_ERROR:
            /* 报警提示持续 800ms 后恢复待机 */
            if(now -s_state_tick > 800U)
            {
                enter_state(DOOR_STATE_IDLE);
            }
            break;

        default:
            enter_state(DOOR_STATE_IDLE);
            break;
    }
}