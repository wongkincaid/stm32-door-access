#ifndef __BSP_KEYPAD_H
#define __BSP_KEYPAD_H

#include "main.h"

/* 初始化矩阵键盘, 如果已经在CubeMX中配置好GPIO, 这里保持空实现即可 */
void BSP_Keypad_Init(void);

/* 扫描 4x4 矩阵键盘
 * 返回值：按下的字符 ('0'~'9', 'A'~'D', '*', '#'), 无按键返回 0
*/
char BSP_Keypad_Scan(void);

#endif /* __BSP_KEYPAD_H */
