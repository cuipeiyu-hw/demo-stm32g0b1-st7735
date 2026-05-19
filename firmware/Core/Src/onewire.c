// onewire.c

#include "onewire.h"
#include "main.h"
#include <stdint.h>

// 初始化 DQ 为输出模式
void OneWire_Init(void) {
  // 默认初始化已在 CubeMX 完成，此处可留空或重置为输出
  HAL_GPIO_WritePin(ONEWIRE_PORT, ONEWIRE_PIN, GPIO_PIN_SET);
}

// 1-Wire 复位时序，返回是否存在设备（0=存在，1=无设备）
uint8_t OneWire_Reset(void) {
  uint8_t presence;

  // 拉低总线至少 480us
  HAL_GPIO_WritePin(ONEWIRE_PORT, ONEWIRE_PIN, GPIO_PIN_RESET);
  delay_us(480);

  // 释放总线（上拉电阻拉高），等待从机响应
  HAL_GPIO_WritePin(ONEWIRE_PORT, ONEWIRE_PIN, GPIO_PIN_SET);
  delay_us(70); // 等待 60～75us

  // 读取总线电平（低表示有设备响应）
  presence = HAL_GPIO_ReadPin(ONEWIRE_PORT, ONEWIRE_PIN);

  delay_us(410); // 完成整个复位周期（总 > 1ms）

  return presence; // 0 = 有设备，1 = 无设备
}

// 写 1 位
void OneWire_WriteBit(uint8_t bit) {
  if (bit) {
    // 写 1：拉低 >1us，然后释放
    HAL_GPIO_WritePin(ONEWIRE_PORT, ONEWIRE_PIN, GPIO_PIN_RESET);
    delay_us(1);
    HAL_GPIO_WritePin(ONEWIRE_PORT, ONEWIRE_PIN, GPIO_PIN_SET);
    delay_us(60);
  } else {
    // 写 0：拉低 60～120us
    HAL_GPIO_WritePin(ONEWIRE_PORT, ONEWIRE_PIN, GPIO_PIN_RESET);
    delay_us(60);
    HAL_GPIO_WritePin(ONEWIRE_PORT, ONEWIRE_PIN, GPIO_PIN_SET);
    delay_us(1);
  }
}

// 读 1 位
uint8_t OneWire_ReadBit(void) {
  uint8_t bit;

  // 1. 主机拉低总线（启动读时隙）
  HAL_GPIO_WritePin(ONEWIRE_PORT, ONEWIRE_PIN, GPIO_PIN_RESET);
  delay_us(1); // 拉低至少 1μs（DS18B20 要求 >1μs）

  // 2. 释放总线（让从机控制）
  HAL_GPIO_WritePin(ONEWIRE_PORT, ONEWIRE_PIN, GPIO_PIN_SET);

  // 3. 【关键】在 15μs 窗口内采样！建议 8～12μs
  delay_us(8); // 等待 8μs（确保从机已驱动总线）

  // 4. 读取电平
  bit = HAL_GPIO_ReadPin(ONEWIRE_PORT, ONEWIRE_PIN);

  // 5. 补足整个时隙到 ≥60μs
  delay_us(52); // 1 + 8 + 52 ≈ 61μs

  return bit;
}

// 写 1 字节（LSB first）
void OneWire_WriteByte(uint8_t byte) {
  for (int i = 0; i < 8; i++) {
    OneWire_WriteBit(byte & 0x01);
    byte >>= 1;
  }
}

// 读 1 字节（LSB first）
uint8_t OneWire_ReadByte(void) {
  uint8_t byte = 0;
  for (int i = 0; i < 8; i++) {
    byte |= (OneWire_ReadBit() << i);
  }
  return byte;
}
