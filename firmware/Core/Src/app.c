#include "app.h"
#include "tim.h"

void ds18b20_Pre10ms(void) {
  if (ds18b20_state == DS18B20_CONVERTING) {
    if (ds18b20_wait_time_ms > 0)
      ds18b20_wait_time_ms -= 10;
  } else if (ds18b20_state == DS18B20_COOLING) {
    if (ds18b20_cool_time_ms > 0)
      ds18b20_cool_time_ms -= 10;
  }
}
// 基于状态的数据获取
void ds18b20_Task(void) {
  if (ds18b20_state == DS18B20_IDLE) {
    // 准备
    for (int i = 0; i < sizeof(ds18b20_rom_list); i++) {
      ds18b20_rom_list[i] = 0;
    }
    ds18b20_device_count = 0;
    ds18b20_ok = false;

    // 搜索设备
    if (DS18B20_SearchRom(ds18b20_rom_list, &ds18b20_device_count)) {
      if (ds18b20_device_count > 0) {
        ds18b20_state = DS18B20_READY;
        ds18b20_conver_times = 0;
        ds18b20_ok = true;
        return;
      }
    }
    // 有问题
    ds18b20_state = DS18B20_COOLING;
    ds18b20_cool_time_ms = DS18B20_COOL_TIME_MS;
  } else if (ds18b20_state == DS18B20_READY) {
    // 启动所有转换
    if (DS18B20_StartConversion(NULL)) {
      ds18b20_state = DS18B20_CONVERTING;
      ds18b20_wait_time_ms = DS18B20_WAIT_TIME_MS;
      // Digits_TempLoading();
    } else {
      // 有问题
      ds18b20_ok = false;
      ds18b20_state = DS18B20_COOLING;
      ds18b20_cool_time_ms = DS18B20_COOL_TIME_MS;
    }
    // 启动设备转换
    // for (int i = 0; i < ds18b20_device_count; i++) {
    //   DS18B20_StartConversion(&ds18b20_rom_list[i * 8]);
    // }
  } else if (ds18b20_state == DS18B20_CONVERTING) {
    if (ds18b20_wait_time_ms == 0) {
      ds18b20_reading_idx = 0;
      ds18b20_state = DS18B20_READING;
    }
  } else if (ds18b20_state == DS18B20_READING) {
    float temp =
        DS18B20_ReadTemperature(&ds18b20_rom_list[ds18b20_reading_idx * 8]);
    if (temp > -999.0f) {
      printf("temp: %.3f C \n", temp);
      //update_temp(temp);
    } else {
      printf("Device Read ERROR!\n");
    }
    // 下一个设备
    ds18b20_reading_idx = (ds18b20_reading_idx + 1) % ds18b20_device_count;
    if (ds18b20_reading_idx == 0) // 全都完成
    {
      ds18b20_state = DS18B20_CONVERTED;
    }
  } else if (ds18b20_state == DS18B20_CONVERTED) {
    ds18b20_conver_times++;
    if (ds18b20_conver_times == DS18B20_MAX_CONVER_TIMES) { // 达到最大次数
      // 重新搜索设备
      ds18b20_state = DS18B20_IDLE;
    } else {
      // 下一波转换
      ds18b20_state = DS18B20_READY;
    }
  } else if (ds18b20_state == DS18B20_COOLING) {
    if (ds18b20_cool_time_ms == 0) {
      // 重新搜索设备
      ds18b20_state = DS18B20_IDLE;
    }
  }
}

void App_Init(void) {
  // 温度采集 单总线初始
  OneWire_Init();
}

// 每10ms 执行一次
void App_Pre10ms(void) {
  ds18b20_Pre10ms();
}

void App_Task(void)
{
  ds18b20_Task();
}
