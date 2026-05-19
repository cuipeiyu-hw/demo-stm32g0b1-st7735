// onewire.h

#ifndef ONEWIRE_H
#define ONEWIRE_H

#include <stdint.h>

// DQ 引脚定义（根据你的硬件修改）
#define ONEWIRE_PORT        GPIOD
#define ONEWIRE_PIN         GPIO_PIN_2

// 函数声明
void OneWire_Init(void);
uint8_t OneWire_Reset(void);
void OneWire_WriteBit(uint8_t bit);
uint8_t OneWire_ReadBit(void);
void OneWire_WriteByte(uint8_t byte);
uint8_t OneWire_ReadByte(void);

#endif
