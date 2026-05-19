// ds18b20.h

#ifndef DS18B20_H
#define DS18B20_H

#include <stdint.h>
#include <stdbool.h>

#define DS18B20_FAMILY_ID   0x28

// 最大支持设备数
#define DS18B20_MAX_DEVICES         8

// 函数声明
bool DS18B20_SearchRom(uint8_t *roms, uint8_t *count);
bool DS18B20_ReadRom(uint8_t *rom);
bool DS18B20_StartConversion(const uint8_t *rom);
float DS18B20_ReadTemperature(const uint8_t *rom);
bool DS18B20_MatchRom(const uint8_t *rom);
void DS18B20_SkipRom(void);

#endif
