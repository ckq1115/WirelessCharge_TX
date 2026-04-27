/**
 * @file    main.c
 * @brief   无线充电发射端主程序
 *
 * 程序入口及应用层初始化/主循环。
 *
 * 移植说明:
 *   1. 在 main() 调用 SystemClock_Config()、MX_GPIO_Init() 等 HAL 初始化函数
 *   2. 实现 platform_get_tick_ms() / platform_delay_ms() / platform_log()
 *   3. 将 COMM_RxTick() 注册到定时器/ADC DMA 中断服务函数中
 *   4. 将 App_Init() + App_Run() 替换到 HAL 生成的 main.c 对应位置
 */

#include "main.h"
#include "wc_tx_config.h"
#include "state_machine.h"
#include "pwm_control.h"
#include "adc_sensing.h"
#include "communication.h"
#include "protection.h"

#include <stdarg.h>
#include <stdio.h>

/* ============================================================
 * 全局模块实例（跨模块共享，extern 声明在各模块内部）
 * ============================================================ */

PwmController_t  g_pwm;
TxStateMachine_t g_sm;

/* ============================================================
 * 平台抽象实现（实际平台替换此处函数体）
 * ============================================================ */

/**
 * @note 实际平台: return HAL_GetTick();
 *       此处提供软件模拟计数（无 OS / RTOS 时）。
 */
static volatile uint32_t s_tick_ms = 0U;

uint32_t platform_get_tick_ms(void)
{
    /*
     * 在裸机环境中，此变量由 SysTick 1 ms 中断自增:
     *
     * void SysTick_Handler(void) {
     *     s_tick_ms++;
     * }
     */
    return s_tick_ms;
}

void platform_delay_ms(uint32_t ms)
{
    /*
     * 实际平台: HAL_Delay(ms);
     * 仿真: 通过循环等待 tick 计数。
     */
    uint32_t start = platform_get_tick_ms();
    while ((platform_get_tick_ms() - start) < ms) {
        /* 等待 */
    }
}

void platform_log(const char *fmt, ...)
{
    /*
     * 实际平台: 通过 UART DMA 发送格式化字符串。
     * 示例:
     *   char buf[128];
     *   va_list args;
     *   va_start(args, fmt);
     *   vsnprintf(buf, sizeof(buf), fmt, args);
     *   va_end(args);
     *   HAL_UART_Transmit(&huart1, (uint8_t *)buf, strlen(buf), 100);
     */
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
}

/* ============================================================
 * 保护回调
 * ============================================================ */

/**
 * @brief  保护模块触发故障时回调，通知状态机进入 FAULT 状态
 */
static void on_fault(TxFaultCode_t code)
{
    SM_SetFault(&g_sm, code);
}

/* ============================================================
 * 应用初始化
 * ============================================================ */

void App_Init(void)
{
    PLATFORM_LOG("========================================\r\n");
    PLATFORM_LOG("  无线充电发射端 (WirelessCharge TX)\r\n");
    PLATFORM_LOG("  版本: 1.0.0\r\n");
    PLATFORM_LOG("========================================\r\n");

    /* 初始化各模块 */
    ADC_Init();
    COMM_Init();
    PROT_Init(on_fault);
    PWM_Init(&g_pwm, WC_TX_FREQ_HZ, WC_TX_DUTY_CYCLE_PCT);
    SM_Init(&g_sm);

    PLATFORM_LOG("[APP] 初始化完成，启动主循环\r\n");
}

/* ============================================================
 * 应用主循环
 * ============================================================ */

void App_Run(void)
{
    static uint32_t s_last_adc_ms  = 0U;
    static uint32_t s_last_comm_ms = 0U;

    uint32_t now = PLATFORM_GET_TICK_MS();

    /* ── 1. 每 1 ms: ADC 采样 + 保护检查 ── */
    if ((now - s_last_adc_ms) >= 1U) {
        s_last_adc_ms = now;

        AdcResult_t adc;
        ADC_Sample(&adc);

        if (adc.valid) {
            PROT_Check(adc.vbus_mv, adc.icoil_ma, adc.temp_c);
        }
    }

    /* ── 2. 每 1 ms: 通信接收 tick ── */
    if ((now - s_last_comm_ms) >= 1U) {
        s_last_comm_ms = now;
        COMM_RxTick();
    }

    /* ── 3. 每次循环: 状态机更新 ── */
    SM_Tick(&g_sm);
}

/* ============================================================
 * 程序入口
 * ============================================================ */

int main(void)
{
    /*
     * ── 平台相关硬件初始化（移植时在此处添加） ──
     *
     * HAL_Init();
     * SystemClock_Config();   // 配置 72 MHz 系统时钟
     * MX_GPIO_Init();         // 初始化 GPIO
     * MX_DMA_Init();          // 初始化 DMA
     * MX_ADC1_Init();         // 初始化 ADC1
     * MX_TIM1_Init();         // 初始化 TIM1 (PWM)
     * MX_TIM2_Init();         // 初始化 TIM2 (通信捕获)
     * MX_USART1_UART_Init();  // 初始化 UART1 (调试)
     */

    App_Init();

    while (1) {
        App_Run();
    }

    /* 不可达 */
    return 0;
}
