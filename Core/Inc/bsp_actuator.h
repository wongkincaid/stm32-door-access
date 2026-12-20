#ifndef __BSP_ACTUATOR_H
#define __BSP_ACTUATOR_H

#include "main.h"

void BSP_Actuator_Init(void);
void BSP_LED_Set(uint8_t on);
void BSP_LED_Toggle(void);
void BSP_Lock_Set(uint8_t unlock);
void BSP_Buzzer_Set(uint8_t on);
void BSP_Buzzer_Beep(uint16_t ms);
void BSP_Actuator_FeedbackKey(void);
void BSP_Actuator_FeedbackError(void);

#endif /* __BSP_ACTUATOR_H */
