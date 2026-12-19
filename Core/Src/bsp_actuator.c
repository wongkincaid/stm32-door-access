#include "bsp_actuator.h"
#include "stm32f1xx_hal.h"
#include "stm32f1xx_hal_gpio.h"

#define LED_PORT    GPIOE
#define LED_PIN     GPIO_PIN_0

#define LOCK_PORT   GPIOE
#define LOCK_PIN    GPIO_PIN_1

#define BUZZER_PORT GPIOC
#define BUZZER_PIN  GPIO_PIN_4

void BSP_Actuator_Init(void)
{
    BSP_LED_Set(0);
    BSP_Lock_Set(0);
    BSP_Buzzer_Set(0);
}

void BSP_LED_Set(uint8_t on)
{
    HAL_GPIO_WritePin(LED_PORT, LED_PIN, on? GPIO_PIN_SET: GPIO_PIN_RESET);
}

void BSP_Lock_Set(uint8_t unlock)
{
    HAL_GPIO_WritePin(LOCK_PORT, LOCK_PIN, unlock? GPIO_PIN_SET: GPIO_PIN_RESET);
}

void BSP_Buzzer_Set(uint8_t on)
{
    HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, on? GPIO_PIN_SET: GPIO_PIN_RESET);
}

void BSP_Buzzer_Beep(uint16_t ms)
{
    BSP_Buzzer_Set(1);
    HAL_Delay(ms);
    BSP_Buzzer_Set(0);
}

void BSP_Actuator_FeedbackKey(void)
{
    BSP_LED_Set(1);
    BSP_Buzzer_Beep(40);
    BSP_LED_Set(0);
}

void BSP_Actuator_FeedbackError()
{
    for(uint8_t i = 0; i < 3; i++)
    {
        BSP_LED_Set(1);
        BSP_Buzzer_Set(1);
        HAL_Delay(100);
        BSP_LED_Set(0);
        BSP_Buzzer_Set(0);
        HAL_Delay(100);
    }
}