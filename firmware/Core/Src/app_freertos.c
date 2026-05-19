/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : app_freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include "st7735.h"
#include "ds18b20.h"
#include "fonts.h"
#include "testimg.h"
#include "onewire.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .priority = (osPriority_t) osPriorityNormal,
  .stack_size = 128 * 4
};
/* Definitions for lcdTask */
osThreadId_t lcdTaskHandle;
const osThreadAttr_t lcdTask_attributes = {
  .name = "lcdTask",
  .priority = (osPriority_t) osPriorityLow,
  .stack_size = 128 * 4
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);
void StartLCDTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* creation of lcdTask */
  lcdTaskHandle = osThreadNew(StartLCDTask, NULL, &lcdTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
volatile static uint16_t fps_ms = 0;
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  printf("default task\n start tim16\n");
  // 启动 1us 定时器
  HAL_TIM_Base_Start(&htim16);
  printf("tim16 stared\n start tim17\n");
  // 启动 10ms 定时器
  HAL_TIM_Base_Start_IT(&htim17);
  printf("tim17 stared\n");

  OneWire_Init();

  // DS18B20 设备列表 最多 MAX_DEVICES 个设备
  uint8_t ds18b20_rom_list[DS18B20_MAX_DEVICES * 8] = {0};
  // 获取到的设备数量
  uint8_t ds18b20_device_count = 0;
  // 当前读取的设备索引
  uint16_t step = 0;
  uint8_t device_idx = 0;
  uint8_t cnv_times = 0;

    printf("Run loop\n");
  /* Infinite loop */
    for (;;) {
      // g_tick_10ms 定义在 main.h 中
      if (g_tick_10ms) {
        g_tick_10ms = false;
        fps_ms += 10;
      }

      step++;
      switch (step) {
      default:
        break;
      // 准备
      case 1:
        for (int i = 0; i < sizeof(ds18b20_rom_list); i++) {
          ds18b20_rom_list[i] = 0;
        }
        ds18b20_device_count = 0;
        device_idx = 0;
        cnv_times = 0;
        break;

      case 4:
        if (!DS18B20_SearchRom(ds18b20_rom_list, &ds18b20_device_count))
        {
          step = 0;
          break;
        }
        // 打印所有
        for (int i = 0; i < ds18b20_device_count; i++) {
          printf("DS18B20 Device #%d: [", i);
          for (int j = 0; j < 8; j++) {
            printf("%02X", ds18b20_rom_list[i * 8 + j]);
          }
          printf("] \n");
        }
        break;

      case 6:
        // 启动所有转换
        if (!DS18B20_StartConversion(NULL)) {
          step = 0;
          break;
        }
        device_idx = 0;
        cnv_times++;
        break;

      case 800:
      case 1200:
        float temp =
            DS18B20_ReadTemperature(&ds18b20_rom_list[device_idx * 8]);
        if (temp > -999.0f) {
          printf("temp: %.3f C \n", temp);
          // update_temp(temp);
        } else {
          printf("Device Read ERROR!\n");
        }
        device_idx = (device_idx + 1) % ds18b20_device_count;
        break;

      case 4000:
        // 累计 5 次转换后，重新开始
        step = cnv_times > 5 ? 0 : 5;
        break;
      }

      osDelay(1);
    }
    /* USER CODE END StartDefaultTask */
}

/* USER CODE BEGIN Header_StartLCDTask */

// 局部刷新测试：静态背景 + 动态元素
static uint32_t tick_count = 0;         // 运行计数
static bool init_done = false;           // 初始化标志
static int ball_x = 80, ball_y = 40;    // 小球位置
static int ball_vx = 1, ball_vy = 1;    // 小球速度
static char time_str[16] = "00:00";      // 时间字符串

// FPS 相关变量
static uint32_t fps_tick_counter = 0;    // 用于 FPS 计算的计数器
static char fps_display_str[8] = "0";     // 显示字符串
static bool fps_color_toggle = false;    // 颜色切换标志

// 更新 FPS 数值和显示
static void updateFpsDisplay(void) {
  fps_tick_counter++;

  // 每秒更新一次 FPS
  if (fps_ms >= 1000) {
    fps_ms = 0;

    snprintf(fps_display_str, sizeof(fps_display_str), "%lu",
             (unsigned long)fps_tick_counter);
    fps_tick_counter = 0;
    fps_color_toggle = !fps_color_toggle;  // 切换颜色


    // 绘制 FPS 显示，颜色交替变化
    uint16_t color = fps_color_toggle ? ST7735_RED : ST7735_CYAN;
    ST7735_WriteString(0, 0, "FPS:", Font_7x10, color, ST7735_BLACK);
    ST7735_WriteString(28, 0, fps_display_str, Font_7x10, color, ST7735_BLACK);
  }
}
void lcdDemo(void) {
    // 首次初始化：绘制静态背景
    if (!init_done) {
        // 填充背景
        ST7735_FillScreen(ST7735_BLACK);

        // 绘制边框
        for (int x = 0; x < ST7735_WIDTH; x++) {
            ST7735_DrawPixel(x, 0, ST7735_BLUE);
            ST7735_DrawPixel(x, ST7735_HEIGHT - 1, ST7735_BLUE);
        }
        for (int y = 0; y < ST7735_HEIGHT; y++) {
            ST7735_DrawPixel(0, y, ST7735_BLUE);
            ST7735_DrawPixel(ST7735_WIDTH - 1, y, ST7735_BLUE);
        }

        // 绘制标题
        ST7735_WriteString(20, 2, "Partial Refresh", Font_7x10, ST7735_CYAN, ST7735_BLACK);
        //ST7735_WriteString(40, 12, "Test", Font_7x10, ST7735_CYAN, ST7735_BLACK);

        // 绘制静态网格
        for (int x = 20; x < ST7735_WIDTH - 20; x += 20) {
            for (int y = 22; y < ST7735_HEIGHT - 2; y++) {
                ST7735_DrawPixel(x, y, 0x1111);
            }
        }
        for (int y = 22; y < ST7735_HEIGHT - 2; y += 10) {
            for (int x = 20; x < ST7735_WIDTH - 20; x++) {
                ST7735_DrawPixel(x, y, 0x1111);
            }
        }

        init_done = true;
    }

    // 绘制移动的小球 (10x10 像素方块)
    // 先擦除旧位置
    ST7735_FillRectangle(ball_x, ball_y, 10, 10, ST7735_BLACK);

    // 更新位置
    ball_x += ball_vx;
    ball_y += ball_vy;

    // 边界碰撞检测
    if (ball_x <= 1 || ball_x >= ST7735_WIDTH - 11) {
        ball_vx = -ball_vx;
    }
    if (ball_y <= 23 || ball_y >= ST7735_HEIGHT - 13) {
        ball_vy = -ball_vy;
    }

    // 绘制新位置
    ST7735_FillRectangle(ball_x, ball_y, 10, 10, ST7735_YELLOW);

    // 更新计时器显示
    uint8_t sec = (tick_count / 100) % 60;
    uint8_t min = (tick_count / 6000) % 60;
    char old_time_str[16];
    strcpy(old_time_str, time_str);
    snprintf(time_str, sizeof(time_str), "%02u:%02u", min, sec);

    // 擦除旧时间 (使用背景色)
    ST7735_WriteString(55, 12, old_time_str, Font_11x18, ST7735_BLACK, ST7735_BLACK);
    // 绘制新时间
    ST7735_WriteString(55, 12, time_str, Font_11x18, ST7735_RED, ST7735_BLACK);

    // 更新 FPS 显示
    updateFpsDisplay();

    tick_count++;
}

/**
* @brief Function implementing the lcdTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartLCDTask */
void StartLCDTask(void *argument)
{
  /* USER CODE BEGIN StartLCDTask */
  printf("lcd task start\nset blk pin high\n");
  HAL_GPIO_WritePin(LCD_BLK_GPIO_Port, LCD_BLK_Pin, GPIO_PIN_SET);
  ST7735_Init();

  // 首次全量刷新，显示静态背景
  ST7735_ClearBuffer(ST7735_BLACK);
  lcdDemo();
  ST7735_Flush();

  /* Infinite loop */
  for(;;)
  {
    lcdDemo();              // 更新 back_buffer 中的内容
    ST7735_PartialRefresh(); // 只刷新变化区域
    osDelay(6);
  }
  /* USER CODE END StartLCDTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

