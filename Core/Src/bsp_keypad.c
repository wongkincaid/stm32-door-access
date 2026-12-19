#include "bsp_keypad.h"
#include "stm32f1xx_hal_gpio.h"

#define KEYPAD_PORT GPIOD

static const char KEY_MAP[4][4] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};

static const uint16_t ROW_PINS[4] = {
    GPIO_PIN_8, GPIO_PIN_9, GPIO_PIN_10, GPIO_PIN_11
};

static const uint16_t COL_PINS[4] = {
    GPIO_PIN_12, GPIO_PIN_13, GPIO_PIN_14, GPIO_PIN_15
};

void BSP_Keypad_Init(void) {
    // GPIO 初始化已经在 CubeMX 中配置，这里保持空实现
    for (int i = 0; i < 4; i++) {
        HAL_GPIO_WritePin(KEYPAD_PORT, ROW_PINS[i], GPIO_PIN_SET); // 设置行引脚为高电平
    }   
}

char BSP_Keypad_Scan(void)
{
    for (int row = 0; row < 4; row++)
    {
        /* 当前行拉低 */
        HAL_GPIO_WritePin(KEYPAD_PORT, ROW_PINS[row], GPIO_PIN_RESET);

        for (int col = 0; col < 4; col++)
        {
            if (HAL_GPIO_ReadPin(KEYPAD_PORT, COL_PINS[col]) == GPIO_PIN_RESET)
            {
                HAL_Delay(20); /* 消抖 */
                if (HAL_GPIO_ReadPin(KEYPAD_PORT, COL_PINS[col]) == GPIO_PIN_RESET)
                {
                    while (HAL_GPIO_ReadPin(KEYPAD_PORT, COL_PINS[col]) == GPIO_PIN_RESET);
                    HAL_GPIO_WritePin(KEYPAD_PORT, ROW_PINS[row], GPIO_PIN_SET); /* 恢复高电平 */
                    return KEY_MAP[row][col];
                }
            }
        }

        /* 恢复高电平 */
        HAL_GPIO_WritePin(KEYPAD_PORT, ROW_PINS[row], GPIO_PIN_SET);
    }
    return 0;
}