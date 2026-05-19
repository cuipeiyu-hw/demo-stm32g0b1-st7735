/* vim: set ai et ts=4 sw=4: */
#include "stm32g0xx_hal.h"
#include "st7735.h"

#include "cmsis_os2.h"
#include "malloc.h"
#include "string.h"
#include <stdbool.h>

#define DELAY 0x80

// DMA 传输完成标志
static volatile bool spi_dma_tx_done = true;

// DMA 传输完成回调
void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *hspi) {
    if (hspi == &ST7735_SPI_PORT) {
        spi_dma_tx_done = true;
        // 调试：翻转 LED 确认回调被调用 (根据实际 GPIO 调整)
        // HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_5);
    }
}

// 定义前后帧缓冲区 (建议放在外部 SRAM 或使用静态全局变量)
uint16_t front_buffer[ST7735_HEIGHT][ST7735_WIDTH]; // 上一帧的实际显示内容
uint16_t back_buffer[ST7735_HEIGHT][ST7735_WIDTH];  // 正在绘制的下一帧内容

// based on Adafruit ST7735 library for Arduino
static const uint8_t
  init_cmds1[] = {            // Init for 7735R, part 1 (red or green tab)
    15,                       // 15 commands in list:
    ST7735_SWRESET,   DELAY,  //  1: Software reset, 0 args, w/delay
      150,                    //     150 ms delay
    ST7735_SLPOUT ,   DELAY,  //  2: Out of sleep mode, 0 args, w/delay
      255,                    //     500 ms delay
    ST7735_FRMCTR1, 3      ,  //  3: Frame rate ctrl - normal mode, 3 args:
      0x01, 0x2C, 0x2D,       //     Rate = fosc/(1x2+40) * (LINE+2C+2D)
    ST7735_FRMCTR2, 3      ,  //  4: Frame rate control - idle mode, 3 args:
      0x01, 0x2C, 0x2D,       //     Rate = fosc/(1x2+40) * (LINE+2C+2D)
    ST7735_FRMCTR3, 6      ,  //  5: Frame rate ctrl - partial mode, 6 args:
      0x01, 0x2C, 0x2D,       //     Dot inversion mode
      0x01, 0x2C, 0x2D,       //     Line inversion mode
    ST7735_INVCTR , 1      ,  //  6: Display inversion ctrl, 1 arg, no delay:
      0x07,                   //     No inversion
    ST7735_PWCTR1 , 3      ,  //  7: Power control, 3 args, no delay:
      0xA2,
      0x02,                   //     -4.6V
      0x84,                   //     AUTO mode
    ST7735_PWCTR2 , 1      ,  //  8: Power control, 1 arg, no delay:
      0xC5,                   //     VGH25 = 2.4C VGSEL = -10 VGH = 3 * AVDD
    ST7735_PWCTR3 , 2      ,  //  9: Power control, 2 args, no delay:
      0x0A,                   //     Opamp current small
      0x00,                   //     Boost frequency
    ST7735_PWCTR4 , 2      ,  // 10: Power control, 2 args, no delay:
      0x8A,                   //     BCLK/2, Opamp current small & Medium low
      0x2A,
    ST7735_PWCTR5 , 2      ,  // 11: Power control, 2 args, no delay:
      0x8A, 0xEE,
    ST7735_VMCTR1 , 1      ,  // 12: Power control, 1 arg, no delay:
      0x0E,
    ST7735_INVOFF , 0      ,  // 13: Don't invert display, no args, no delay
    ST7735_MADCTL , 1      ,  // 14: Memory access control (directions), 1 arg:
      ST7735_ROTATION,        //     row addr/col addr, bottom to top refresh
    ST7735_COLMOD , 1      ,  // 15: set color mode, 1 arg, no delay:
      0x05 },                 //     16-bit color

#if (defined(ST7735_IS_128X128) || defined(ST7735_IS_160X128))
  init_cmds2[] = {            // Init for 7735R, part 2 (1.44" display)
    2,                        //  2 commands in list:
    ST7735_CASET  , 4      ,  //  1: Column addr set, 4 args, no delay:
      0x00, 0x00,             //     XSTART = 0
      0x00, 0x7F,             //     XEND = 127
    ST7735_RASET  , 4      ,  //  2: Row addr set, 4 args, no delay:
      0x00, 0x00,             //     XSTART = 0
      0x00, 0x7F },           //     XEND = 127
#endif // ST7735_IS_128X128

#ifdef ST7735_IS_160X80
  init_cmds2[] = {            // Init for 7735S, part 2 (160x80 display)
    3,                        //  3 commands in list:
    ST7735_CASET  , 4      ,  //  1: Column addr set, 4 args, no delay:
      0x00, 0x00,             //     XSTART = 0
      0x00, 0x4F,             //     XEND = 79
    ST7735_RASET  , 4      ,  //  2: Row addr set, 4 args, no delay:
      0x00, 0x00,             //     XSTART = 0
      0x00, 0x9F ,            //     XEND = 159
    ST7735_INVON, 0 },        //  3: Invert colors
#endif

  init_cmds3[] = {            // Init for 7735R, part 3 (red or green tab)
    4,                        //  4 commands in list:
    ST7735_GMCTRP1, 16      , //  1: Gamma Adjustments (pos. polarity), 16 args, no delay:
      0x02, 0x1c, 0x07, 0x12,
      0x37, 0x32, 0x29, 0x2d,
      0x29, 0x25, 0x2B, 0x39,
      0x00, 0x01, 0x03, 0x10,
    ST7735_GMCTRN1, 16      , //  2: Gamma Adjustments (neg. polarity), 16 args, no delay:
      0x03, 0x1d, 0x07, 0x06,
      0x2E, 0x2C, 0x29, 0x2D,
      0x2E, 0x2E, 0x37, 0x3F,
      0x00, 0x00, 0x02, 0x10,
    ST7735_NORON  ,    DELAY, //  3: Normal display on, no args, w/delay
      10,                     //     10 ms delay
    ST7735_DISPON ,    DELAY, //  4: Main screen turn on, no args w/delay
      100 };                  //     100 ms delay

static void ST7735_Select() {
    HAL_GPIO_WritePin(ST7735_CS_GPIO_Port, ST7735_CS_Pin, GPIO_PIN_RESET);
}

void ST7735_Unselect() {
    HAL_GPIO_WritePin(ST7735_CS_GPIO_Port, ST7735_CS_Pin, GPIO_PIN_SET);
}

static void ST7735_Reset() {
    HAL_GPIO_WritePin(ST7735_RES_GPIO_Port, ST7735_RES_Pin, GPIO_PIN_RESET);
    // HAL_Delay(5);
    osDelay(5);
    HAL_GPIO_WritePin(ST7735_RES_GPIO_Port, ST7735_RES_Pin, GPIO_PIN_SET);
}

static void ST7735_WriteCommand(uint8_t cmd) {
    // 等待之前的 DMA 传输完成
    while (!spi_dma_tx_done) {
        osDelay(1);
    }
    HAL_GPIO_WritePin(ST7735_DC_GPIO_Port, ST7735_DC_Pin, GPIO_PIN_RESET);
    spi_dma_tx_done = false;
    HAL_SPI_Transmit_DMA(&ST7735_SPI_PORT, &cmd, sizeof(cmd));
}

static void ST7735_WriteData(uint8_t* buff, size_t buff_size) {
    // 等待之前的 DMA 传输完成
    while (!spi_dma_tx_done) {
        osDelay(1);
    }

    HAL_GPIO_WritePin(ST7735_DC_GPIO_Port, ST7735_DC_Pin, GPIO_PIN_SET);
    spi_dma_tx_done = false;
    HAL_SPI_Transmit_DMA(&ST7735_SPI_PORT, buff, buff_size);
}

static void ST7735_ExecuteCommandList(const uint8_t *addr) {
    uint8_t numCommands, numArgs;
    uint16_t ms;

    numCommands = *addr++;
    while(numCommands--) {
        uint8_t cmd = *addr++;
        ST7735_WriteCommand(cmd);

        numArgs = *addr++;
        // If high bit set, delay follows args
        ms = numArgs & DELAY;
        numArgs &= ~DELAY;
        if(numArgs) {
            ST7735_WriteData((uint8_t*)addr, numArgs);
            addr += numArgs;
        }

        if(ms) {
            ms = *addr++;
            if(ms == 255) ms = 500;
            //HAL_Delay(ms);
            osDelay(ms);
        }
    }
}

static void ST7735_SetAddressWindow(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1) {
    // column address set
    ST7735_WriteCommand(ST7735_CASET);
    uint8_t data[] = { 0x00, x0, 0x00, x1 };
    ST7735_WriteData(data, sizeof(data));

    // row address set
    ST7735_WriteCommand(ST7735_RASET);
    data[1] = y0;
    data[3] = y1;
    ST7735_WriteData(data, sizeof(data));

    // write to RAM
    ST7735_WriteCommand(ST7735_RAMWR);
}

void ST7735_Init() {
    ST7735_Select();
    ST7735_Reset();
    ST7735_ExecuteCommandList(init_cmds1);
    ST7735_ExecuteCommandList(init_cmds2);
    ST7735_ExecuteCommandList(init_cmds3);
    ST7735_Unselect();
}

void ST7735_DrawPixel(uint16_t x, uint16_t y, uint16_t color) {
    if((x >= ST7735_WIDTH) || (y >= ST7735_HEIGHT))
        return;

    back_buffer[y][x] = color;
}

static void ST7735_WriteChar(uint16_t x, uint16_t y, char ch, FontDef font, uint16_t color, uint16_t bgcolor) {
    uint32_t i, b, j;

    for(i = 0; i < font.height; i++) {
        b = font.data[(ch - 32) * font.height + i];
        for(j = 0; j < font.width; j++) {
            if((b << j) & 0x8000)  {
                back_buffer[y + i][x + j] = color;
            } else {
                back_buffer[y + i][x + j] = bgcolor;
            }
        }
    }
}

/*
Simpler (and probably slower) implementation:

static void ST7735_WriteChar(uint16_t x, uint16_t y, char ch, FontDef font, uint16_t color) {
    uint32_t i, b, j;

    for(i = 0; i < font.height; i++) {
        b = font.data[(ch - 32) * font.height + i];
        for(j = 0; j < font.width; j++) {
            if((b << j) & 0x8000)  {
                ST7735_DrawPixel(x + j, y + i, color);
            }
        }
    }
}
*/

void ST7735_WriteString(uint16_t x, uint16_t y, const char* str, FontDef font, uint16_t color, uint16_t bgcolor) {
    while(*str) {
        if(x + font.width >= ST7735_WIDTH) {
            x = 0;
            y += font.height;
            if(y + font.height >= ST7735_HEIGHT) {
                break;
            }

            if(*str == ' ') {
                // skip spaces in the beginning of the new line
                str++;
                continue;
            }
        }

        ST7735_WriteChar(x, y, *str, font, color, bgcolor);
        x += font.width;
        str++;
    }
}

void ST7735_FillRectangle(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color) {
    // clipping
    if((x >= ST7735_WIDTH) || (y >= ST7735_HEIGHT)) return;
    if((x + w - 1) >= ST7735_WIDTH) w = ST7735_WIDTH - x;
    if((y + h - 1) >= ST7735_HEIGHT) h = ST7735_HEIGHT - y;

    for(uint16_t row = y; row < y + h; row++) {
        for(uint16_t col = x; col < x + w; col++) {
            back_buffer[row][col] = color;
        }
    }
}

void ST7735_FillRectangleFast(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color) {
    // clipping
    if((x >= ST7735_WIDTH) || (y >= ST7735_HEIGHT)) return;
    if((x + w - 1) >= ST7735_WIDTH) w = ST7735_WIDTH - x;
    if((y + h - 1) >= ST7735_HEIGHT) h = ST7735_HEIGHT - y;

    for(uint16_t row = y; row < y + h; row++) {
        for(uint16_t col = x; col < x + w; col++) {
            back_buffer[row][col] = color;
        }
    }
}

void ST7735_FillScreen(uint16_t color) {
    ST7735_ClearBuffer(color);
}

void ST7735_FillScreenFast(uint16_t color) {
    ST7735_ClearBuffer(color);
}

void ST7735_DrawImage(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint16_t* data) {
    if((x >= ST7735_WIDTH) || (y >= ST7735_HEIGHT)) return;
    if((x + w - 1) >= ST7735_WIDTH) return;
    if((y + h - 1) >= ST7735_HEIGHT) return;

    for(uint16_t row = 0; row < h; row++) {
        for(uint16_t col = 0; col < w; col++) {
            back_buffer[y + row][x + col] = data[row * w + col];
        }
    }
}

void ST7735_InvertColors(bool invert) {
    ST7735_Select();
    ST7735_WriteCommand(invert ? ST7735_INVON : ST7735_INVOFF);
    ST7735_Unselect();
}

void ST7735_SetGamma(GammaDef gamma)
{
	ST7735_Select();
	ST7735_WriteCommand(ST7735_GAMSET);
	ST7735_WriteData((uint8_t *) &gamma, sizeof(gamma));
	ST7735_Unselect();
}

// 局部刷新
void ST7735_PartialRefresh(void) {
    int min_x = ST7735_WIDTH, min_y = ST7735_HEIGHT;
    int max_x = -1, max_y = -1;
    int hasChanged = 0;

    // 1. 遍历全图，找出前后帧不一致的区域边界
    for (int y = 0; y < ST7735_HEIGHT; y++) {
        for (int x = 0; x < ST7735_WIDTH; x++) {
            if (back_buffer[y][x] != front_buffer[y][x]) {
                hasChanged += 1;
                if (x < min_x) min_x = x;
                if (x > max_x) max_x = x;
                if (y < min_y) min_y = y;
                if (y > max_y) max_y = y;
            }
        }
    }

    // 2. 如果有变化，则进行局部刷新
    if (hasChanged) {
        // 注意：部分 ST7735 模组存在物理偏移，请根据屏幕实际情况补偿
        uint8_t offset_x = ST7735_XSTART;
        uint8_t offset_y = ST7735_YSTART;

        ST7735_Select();

        // 设置要刷新的脏矩形区域 (CASET 和 RASET)
        ST7735_SetAddressWindow(min_x + offset_x, min_y + offset_y, max_x + offset_x, max_y + offset_y);

        // 发送写内存命令 (RAMWR)
        ST7735_WriteCommand(ST7735_RAMWR);

        // 提取脏矩形内的像素数据并发送
        for (int y = min_y; y <= max_y; y++) {
            // 逐像素发送，每像素2字节 (RGB565)
            for (int x = min_x; x <= max_x; x++) {
                uint8_t pixel_data[] = { back_buffer[y][x] >> 8, back_buffer[y][x] & 0xFF };
                ST7735_WriteData(pixel_data, sizeof(pixel_data));
            }
        }

        ST7735_Unselect();

        // 3. 刷新完成后，将 back_buffer 的内容同步到 front_buffer，准备下一帧对比
        memcpy(front_buffer, back_buffer, sizeof(front_buffer));
    }
}

void ST7735_Flush(void) {
    // 全量刷新：将整个 back_buffer 写入屏幕
    ST7735_Select();
    ST7735_SetAddressWindow(ST7735_XSTART, ST7735_YSTART,
                            ST7735_XSTART + ST7735_WIDTH - 1,
                            ST7735_YSTART + ST7735_HEIGHT - 1);
    ST7735_WriteCommand(ST7735_RAMWR);

    for (int y = 0; y < ST7735_HEIGHT; y++) {
        for (int x = 0; x < ST7735_WIDTH; x++) {
            uint8_t pixel_data[] = { back_buffer[y][x] >> 8, back_buffer[y][x] & 0xFF };
            ST7735_WriteData(pixel_data, sizeof(pixel_data));
        }
    }

    ST7735_Unselect();
    memcpy(front_buffer, back_buffer, sizeof(front_buffer));
}

void ST7735_ClearBuffer(uint16_t color) {
    for (int y = 0; y < ST7735_HEIGHT; y++) {
        for (int x = 0; x < ST7735_WIDTH; x++) {
            back_buffer[y][x] = color;
        }
    }
}
