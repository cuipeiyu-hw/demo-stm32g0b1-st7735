#ifndef APP_H
#define APP_H

#include "main.h"
#include <stdint.h>
#include <stdio.h>
#include "ds18b20.h"
#include "onewire.h"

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
// 当前状态
static Ds18b20State ds18b20_state = DS18B20_IDLE;
// DS18B20 是否可用 （先决条件）
static bool ds18b20_ok = false;
// DS18B20 设备列表 最多 MAX_DEVICES 个设备
static uint8_t ds18b20_rom_list[DS18B20_MAX_DEVICES * 8] = {0};
// 获取到的设备数量
static uint8_t ds18b20_device_count = 0;
// 记录转换次数 当达到 5 次时（大约5s左右）标记 ds18b20_ok = false; (重新搜索总线设备)
#define DS18B20_MAX_CONVER_TIMES 5
static uint8_t ds18b20_conver_times = 0;
// 等待转换的时长
#define DS18B20_WAIT_TIME_MS 800
static uint32_t ds18b20_wait_time_ms = 0;
// 冷却的时长
#define DS18B20_COOL_TIME_MS 2000
static uint32_t ds18b20_cool_time_ms = 0;
// 当前读取的设备索引
static uint8_t ds18b20_reading_idx = 0;
// 最高温度
static float ds18b20_max_temp = 0.0f;

void App_Init(void);
void App_Pre10ms(void);
void App_Task(void);

#endif // APP_H
