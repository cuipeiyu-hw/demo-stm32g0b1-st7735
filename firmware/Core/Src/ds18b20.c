// ds18b20.c
#include "ds18b20.h"
#include "onewire.h"
#include <stdio.h>
#include <string.h>

// 全局搜索状态（必须保留跨调用）
static uint8_t LastDiscrepancy = 0;
static uint8_t LastFamilyDiscrepancy = 0;
static uint8_t LastDeviceFlag = 0;
static uint8_t ROM_NO[8] = {0};

// CRC8 函数（保持不变）
static uint8_t CRC8(const uint8_t *data, uint8_t len) {
  uint8_t crc = 0;
  for (uint8_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t j = 0; j < 8; j++) {
      if (crc & 0x01) {
        crc = (crc >> 1) ^ 0x8C;
      } else {
        crc >>= 1;
      }
    }
  }
  return crc;
}

// 发送 Match ROM 命令（选择特定设备）
bool DS18B20_MatchRom(const uint8_t *rom) {
  if (OneWire_Reset())
    return false;
  OneWire_WriteByte(0x55); // MATCH ROM
  for (int i = 0; i < 8; i++) {
    OneWire_WriteByte(rom[i]);
  }
  return true;
}

// 发送 Skip ROM 命令（仅当总线上只有一个设备时使用）
void DS18B20_SkipRom(void) {
  OneWire_WriteByte(0xCC); // SKIP ROM
}

// 读取单个设备的 ROM（仅适用于单设备）
bool DS18B20_ReadRom(uint8_t *rom) {
  if (OneWire_Reset())
    return false;
  OneWire_WriteByte(0x33); // READ ROM
  for (int i = 0; i < 8; i++) {
    rom[i] = OneWire_ReadByte();
  }
  // 可选：校验 CRC
  return (CRC8(rom, 7) == rom[7]) && (rom[0] == DS18B20_FAMILY_ID);
}
/**
 * @brief  启动所有或指定 DS18B20 的温度转换
 * @param  rom: 设备 ROM；若为 NULL，则对所有设备广播（慎用！）
 * @return true 成功，false 总线无响应
 */
bool DS18B20_StartConversion(const uint8_t *rom) {
  if (OneWire_Reset()) {
    return false;
  }

  if (rom != NULL) {
    OneWire_WriteByte(0x55); // MATCH ROM
    for (int i = 0; i < 8; i++) {
      OneWire_WriteByte(rom[i]);
    }
  } else {
    OneWire_WriteByte(0xCC); // SKIP ROM
  }

  OneWire_WriteByte(0x44); // CONVERT T
  return true;
}
/**
 * @brief  从指定 DS18B20 读取温度值（需提前启动转换）
 * @param  rom: 设备的 8 字节 ROM ID；若为 NULL 且总线仅一个设备，使用 Skip ROM
 * @return 温度值（℃），若出错返回 -999.0f（避免与真实低温混淆）
 */
float DS18B20_ReadTemperature(const uint8_t *rom) {
  uint8_t scratchpad[9];

  // Step 1: Reset
  if (OneWire_Reset()) {
    return -999.0f;
  }

  // Step 2: Select device
  if (rom != NULL) {
    OneWire_WriteByte(0x55);
    for (int i = 0; i < 8; i++) {
      OneWire_WriteByte(rom[i]);
    }
  } else {
    OneWire_WriteByte(0xCC);
  }

  // Step 3: Read Scratchpad
  OneWire_WriteByte(0xBE);

  for (int i = 0; i < 9; i++) {
    scratchpad[i] = OneWire_ReadByte();
  }

  // Step 4: CRC check
  uint8_t crc_calc = CRC8(scratchpad, 8);

  if (crc_calc != scratchpad[8]) {
    return -999.0f;
  }

  // Step 5: Parse temperature
  int16_t raw = (scratchpad[1] << 8) | scratchpad[0];
  float temp = raw * 0.0625f;

  return temp;
}

// ROM 搜索
bool DS18B20_SearchRom(uint8_t *roms, uint8_t *count) {
  uint8_t devices_found = 0;
  *count = 0;

  // 重置全局搜索状态（开始全新搜索）
  LastDiscrepancy = 0;
  LastFamilyDiscrepancy = 0;
  LastDeviceFlag = 0;
  memset(ROM_NO, 0, sizeof(ROM_NO));

  do {
    // 1. 发送复位
    if (OneWire_Reset()) {
      printf("ERROR: No presence pulse detected!\n");
      break;
    }

    // 2. 发送 SEARCH ROM 命令
    OneWire_WriteByte(0xF0);

    // 3. 逐位搜索 64 位 ROM
    uint8_t id_bit, cmp_id_bit, search_direction;
    uint8_t rom_byte_number = 0;
    uint8_t rom_bit_mask = 1;
    uint8_t last_zero = 0;  // 本轮中方向为 0 的最后冲突位（局部变量！）
    bool search_error = false;

    for (int bit_index = 1; bit_index <= 64; bit_index++) {
      id_bit = OneWire_ReadBit();
      cmp_id_bit = OneWire_ReadBit();

      // 检查总线错误
      if (id_bit && cmp_id_bit) {
        printf("BUS ERROR! (both 1)\n");
        search_error = true;
        break;
      }

      // 决策搜索方向
      if (!id_bit && !cmp_id_bit) {
        // 冲突：多个设备在此位不同
        if (bit_index == LastDiscrepancy) {
          search_direction = 1;
        } else if (bit_index < LastDiscrepancy) {
          // 沿用上次路径
          search_direction =
              (ROM_NO[rom_byte_number] & rom_bit_mask) ? 1 : 0;
        } else {
          // bit_index > LastDiscrepancy：选择 0 方向
          search_direction = 0;
          last_zero = bit_index;
        }

        // ★ 记录本轮中方向为 0 的最后冲突位
        if (search_direction == 0) {
          last_zero = bit_index;
        }
      } else {
        // 无冲突
        search_direction = id_bit;
      }

      // 更新 ROM_NO
      if (search_direction) {
        ROM_NO[rom_byte_number] |= rom_bit_mask;
      } else {
        ROM_NO[rom_byte_number] &= ~rom_bit_mask;
      }

      // 主机发送决策
      OneWire_WriteBit(search_direction);

      // 移位准备下一位
      if (rom_bit_mask == 0x80) {
        rom_byte_number++;
        rom_bit_mask = 1;
      } else {
        rom_bit_mask <<= 1;
      }
    }

    if (search_error) {
      printf("Search aborted due to bus error.\n");
      break;
    }

    // 成功读取 64 位，校验并保存
    //printf("\nRaw ROM: #%d [", devices_found);
    //for (int i = 0; i < 8; i++) {
    //    printf("%02X", ROM_NO[i]);
    //}
    //printf("] \n");

    uint8_t crc_calc = CRC8(ROM_NO, 7);

    if (ROM_NO[0] == DS18B20_FAMILY_ID && crc_calc == ROM_NO[7]) {
      memcpy(&roms[devices_found * 8], ROM_NO, 8);
      devices_found++;

      if (devices_found >= DS18B20_MAX_DEVICES) {
        printf("Max device limit reached.\n");
        break;
      }
    } else {
      printf("✗ Invalid ROM or wrong family ID (expected 0x%02X, got 0x%02X)\n",
             DS18B20_FAMILY_ID, ROM_NO[0]);
    }

    // 5. ★ 将局部 last_zero 赋给全局 LastDiscrepancy
    LastDiscrepancy = last_zero;
    if (LastDiscrepancy == 0) {
      LastDeviceFlag = 1;
    } else {
      // printf("LastDiscrepancy=[%d] --- Continue searching.\n", LastDiscrepancy);
    }

  } while (!LastDeviceFlag && devices_found < DS18B20_MAX_DEVICES);

  *count = devices_found;
  return (devices_found > 0);
}
