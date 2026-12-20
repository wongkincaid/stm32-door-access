#pragma once

#include <stdint.h>

typedef enum {
    DOOR_STATE_IDLE = 0,    /* 待机/锁定态 */
    DOOR_STATE_INPUT,       /* 密码输入态 */
    DOOR_STATE_UNLOCKED,    /* 开锁态（延时自动上锁） */
    DOOR_STATE_ERROR        /* 密码错误报警态 */
} DoorState_t;

void App_Door_Init(void);
void App_Door_Task(void);   /* 放在 main.c 的 while(1) 中非阻塞轮询 */