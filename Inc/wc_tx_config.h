/**
 * @file    wc_tx_config.h
 * @brief   无线充电发射端全局配置参数
 *
 * 本文件定义了无线充电发射端所有可调参数，包括工作频率、
 * 保护阈值、通信参数等。根据实际硬件修改对应宏定义。
 */

#ifndef WC_TX_CONFIG_H
#define WC_TX_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================
 * 系统时钟 (单位: Hz)
 * ============================================================ */
#define SYSCLK_FREQ_HZ          72000000UL  /**< 系统时钟频率 72 MHz (STM32F103) */

/* ============================================================
 * PWM / 谐振频率配置
 * ============================================================ */
#define WC_TX_FREQ_HZ           100000UL    /**< 默认发射频率 100 kHz */
#define WC_TX_FREQ_MIN_HZ        87700UL    /**< 最低工作频率 87.7 kHz (Qi 规范) */
#define WC_TX_FREQ_MAX_HZ       205000UL    /**< 最高工作频率 205 kHz (Qi 规范) */
#define WC_TX_DUTY_CYCLE_PCT        50U     /**< 默认占空比 50% */

/* ============================================================
 * 数字 Ping 参数
 * ============================================================ */
#define PING_BURST_DURATION_MS      2U      /**< 单次 Ping 脉冲持续时间 2 ms */
#define PING_INTERVAL_MS          500U      /**< Ping 间隔 500 ms */
#define PING_TIMEOUT_MS          2000U      /**< 未收到响应超时时间 2 s */

/* ============================================================
 * 保护阈值
 * ============================================================ */
#define OVP_THRESHOLD_MV        12500U      /**< 过压保护阈值 12.5 V */
#define OVP_HYSTERESIS_MV         200U      /**< 过压迟滞 200 mV */

#define OCP_THRESHOLD_MA         2000U      /**< 过流保护阈值 2 A */
#define OCP_HYSTERESIS_MA          50U      /**< 过流迟滞 50 mA */

#define OTP_THRESHOLD_C            85U      /**< 过温保护阈值 85°C */
#define OTP_HYSTERESIS_C            5U      /**< 过温迟滞 5°C */

/* ============================================================
 * 功率控制
 * ============================================================ */
#define WC_TX_POWER_MAX_W           5U      /**< 最大输出功率 5 W */
#define WC_TX_POWER_STEP_PCT        1U      /**< 每步功率调整量 1% */
#define WC_TX_FREQ_STEP_HZ        500U      /**< 每步频率调整量 500 Hz */

/* ============================================================
 * 通信 (反向散射调制) 参数
 * ============================================================ */
#define COMM_BIT_RATE_BPS         2000U     /**< 数据速率 2 kbps (Qi 基础速率) */
#define COMM_PREAMBLE_BITS           11U    /**< 前导码位数 */
#define COMM_RX_TIMEOUT_MS          100U    /**< 接收超时 100 ms */

/* ============================================================
 * ADC 校准
 * ============================================================ */
#define ADC_VREF_MV              3300U      /**< ADC 参考电压 3.3 V */
#define ADC_RESOLUTION_BITS        12U      /**< ADC 分辨率 12 位 */
#define ADC_VBUS_RATIO_NUM           4U     /**< Vbus 分压比分子 (4:1 分压) */
#define ADC_VBUS_RATIO_DEN           1U     /**< Vbus 分压比分母 */
#define ADC_ISENSE_MV_PER_A        100U     /**< 电流采样电阻 (100 mV/A) */

/* ============================================================
 * 状态机超时
 * ============================================================ */
#define SM_IDENTIFICATION_TIMEOUT_MS  1000U /**< 识别阶段超时 1 s */
#define SM_CONFIG_TIMEOUT_MS          1000U /**< 配置阶段超时 1 s */
#define SM_FAULT_RECOVERY_MS          3000U /**< 故障恢复等待时间 3 s */

#ifdef __cplusplus
}
#endif

#endif /* WC_TX_CONFIG_H */
