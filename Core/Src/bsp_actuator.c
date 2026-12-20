/**
 * 
*/
#include "bsp_actuator.h"
#include "stm32f103xe.h"
#include "stm32f1xx_hal.h"
#include "stm32f1xx_hal_gpio.h"

#define LED_PORT    GPIOE
#define LED_PIN     GPIO_PIN_0

#define LOCK_PORT   GPIOA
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

void BSP_LED_Toggle()
{
    HAL_GPIO_TogglePin(GPIOE, GPIO_PIN_0);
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

/**
* 每次按按键，都会调用这个函数。
* 动作：点亮LED, 让蜂鸣器“滴”一声（40ms）然后灭掉。
*/
void BSP_Actuator_FeedbackKey(void)
{
    BSP_LED_Set(1);
    BSP_Buzzer_Beep(40);
    BSP_LED_Set(0);
}

/**
* 输入完密码按“#”键，如果发现输错密码，都会调用这个函数。
* 动作：亮LED蜂鸣器响100ms，灭LED蜂鸣器静音100ms，循环 3 次。总体上就是快速“滴滴滴”三声，伴随LED快闪 3 下。
* 注： 这里用了阻塞函数，在这600毫秒输入是无响应的，如果想有反应，改成HAL_GetTick()计时。
*/
void BSP_Actuator_FeedbackError(void)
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