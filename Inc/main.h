/**
 * @file    main.h
 * @brief   无线充电发射端主程序头文件
 */

#ifndef MAIN_H
#define MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/* ────────────────── 平台抽象宏 ────────────────── */

/**
 * @brief  获取系统毫秒时间戳
 *         在实际平台上替换为 HAL_GetTick() 或 SysTick 计数器读取。
 */
#ifndef PLATFORM_GET_TICK_MS
#define PLATFORM_GET_TICK_MS()   platform_get_tick_ms()
#endif

/**
 * @brief  毫秒延时
 *         在实际平台上替换为 HAL_Delay() 或 vTaskDelay()。
 */
#ifndef PLATFORM_DELAY_MS
#define PLATFORM_DELAY_MS(ms)    platform_delay_ms(ms)
#endif

/**
 * @brief  调试日志输出
 *         在实际平台上替换为 printf() 或 UART 发送函数。
 */
#ifndef PLATFORM_LOG
#define PLATFORM_LOG(fmt, ...)   platform_log(fmt, ##__VA_ARGS__)
#endif

/* ────────────────── 平台抽象函数声明 ────────────────── */

/**
 * @brief  返回系统运行毫秒数（平台实现）
 */
uint32_t platform_get_tick_ms(void);

/**
 * @brief  延时 ms 毫秒（平台实现）
 */
void platform_delay_ms(uint32_t ms);

/**
 * @brief  调试日志输出（平台实现）
 */
void platform_log(const char *fmt, ...);

/* ────────────────── 应用入口声明 ────────────────── */

/**
 * @brief  应用初始化，在 main() 中调用一次
 */
void App_Init(void);

/**
 * @brief  应用主循环体，在 while(1) 中反复调用
 */
void App_Run(void);

#ifdef __cplusplus
}
#endif

#endif /* MAIN_H */
