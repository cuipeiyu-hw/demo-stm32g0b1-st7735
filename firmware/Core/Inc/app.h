#ifndef APP_H
#define APP_H

#include "ds18b20.h"

typedef enum
{
    DS18B20_IDLE,       // 空闲状态
    DS18B20_SEARCHING,  // 正在搜索
    DS18B20_READY,      // 准备就绪
    DS18B20_CONVERTING, // 正在转换
    DS18B20_CONVERTED,  // 转换完成
    DS18B20_READING,    // 读取中
    DS18B20_COOLING,    // 冷却中
} Ds18b20State;

void App_Init(void);
void App_Pre10ms(void);
void App_Task(void);

#endif // APP_H
