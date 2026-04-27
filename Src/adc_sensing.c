/**
 * @file    adc_sensing.c
 * @brief   无线充电发射端 ADC 采样实现
 *
 * 硬件平台: STM32F103
 *   - ADC1 通道 0 (PA0): Vbus 分压采样
 *   - ADC1 通道 1 (PA1): 线圈电流采样（运放输出）
 *   - ADC1 通道 16    : 内部温度传感器
 *
 * 移植说明:
 *   替换各函数内的平台相关调用即可。
 */

#include "adc_sensing.h"
#include "wc_tx_config.h"
#include "main.h"

/* ────────────────── 内部状态 ────────────────── */

static AdcResult_t s_last_result;

/* ADC 满量程值 */
#define ADC_FULL_SCALE   ((1U << ADC_RESOLUTION_BITS) - 1U)   /* 4095 */

/* ────────────────── 内部工具 ────────────────── */

/**
 * @brief  将 ADC 原始值转换为电压 mV
 */
static uint32_t raw_to_mv(uint32_t raw)
{
    return (raw * ADC_VREF_MV) / ADC_FULL_SCALE;
}

/**
 * @brief  将 Vbus 采样通道电压转换为实际 Vbus (mV)
 *         补偿分压比 ADC_VBUS_RATIO_NUM : ADC_VBUS_RATIO_DEN
 */
static uint32_t mv_to_vbus(uint32_t ch_mv)
{
    return ch_mv * ADC_VBUS_RATIO_NUM / ADC_VBUS_RATIO_DEN;
}

/**
 * @brief  将电流采样通道电压转换为电流 mA
 *         采样电阻产生 ADC_ISENSE_MV_PER_A mV/A
 */
static uint32_t mv_to_current_ma(uint32_t ch_mv)
{
    /* 防止除零 */
    if (ADC_ISENSE_MV_PER_A == 0U) {
        return 0U;
    }
    return (ch_mv * 1000U) / ADC_ISENSE_MV_PER_A;
}

/**
 * @brief  将内部温度传感器 ADC 原始值转换为温度 °C
 *         STM32F103 内部温度传感器公式:
 *         Temp = (V25 - Vsense) / Avg_Slope + 25
 *         V25 = 1.43 V, Avg_Slope = 4.3 mV/°C (典型值)
 */
static int32_t raw_to_temp_c(uint32_t raw)
{
    /* V25 典型值 1430 mV, 斜率 4.3 mV/°C -> 43 * 0.1 mV/°C */
    const int32_t V25_MV    = 1430;
    const int32_t SLOPE_UV  = 4300; /* uV/°C -> 实际使用 mV * 10 */
    int32_t vsense_mv = (int32_t)raw_to_mv(raw);
    int32_t temp = ((V25_MV - vsense_mv) * 1000) / SLOPE_UV + 25;
    return temp;
}

/* ────────────────── 公共 API 实现 ────────────────── */

void ADC_Init(void)
{
    s_last_result.valid = false;

    /*
     * ── 平台相关初始化（STM32 HAL 伪代码） ──
     *
     * ADC_HandleTypeDef hadc1 = {0};
     * hadc1.Instance                   = ADC1;
     * hadc1.Init.ScanConvMode          = ADC_SCAN_ENABLE;
     * hadc1.Init.ContinuousConvMode    = DISABLE;
     * hadc1.Init.DiscontinuousConvMode = DISABLE;
     * hadc1.Init.ExternalTrigConv      = ADC_SOFTWARE_START;
     * hadc1.Init.DataAlign             = ADC_DATAALIGN_RIGHT;
     * hadc1.Init.NbrOfConversion       = 3;
     * HAL_ADC_Init(&hadc1);
     *
     * ADC_ChannelConfTypeDef sConfig = {0};
     * // 通道 0: Vbus
     * sConfig.Channel      = ADC_CHANNEL_0;
     * sConfig.Rank         = ADC_REGULAR_RANK_1;
     * sConfig.SamplingTime = ADC_SAMPLETIME_55CYCLES_5;
     * HAL_ADC_ConfigChannel(&hadc1, &sConfig);
     * // 通道 1: Icoil
     * sConfig.Channel = ADC_CHANNEL_1;
     * sConfig.Rank    = ADC_REGULAR_RANK_2;
     * HAL_ADC_ConfigChannel(&hadc1, &sConfig);
     * // 通道 16: 内部温度传感器
     * sConfig.Channel      = ADC_CHANNEL_TEMPSENSOR;
     * sConfig.Rank         = ADC_REGULAR_RANK_3;
     * sConfig.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
     * HAL_ADC_ConfigChannel(&hadc1, &sConfig);
     *
     * HAL_ADCEx_Calibration_Start(&hadc1);
     */

    PLATFORM_LOG("[ADC] 初始化完成\r\n");
}

void ADC_Sample(AdcResult_t *result)
{
    /*
     * ── 平台相关采样（STM32 HAL 伪代码） ──
     *
     * HAL_ADC_Start(&hadc1);
     * HAL_ADC_PollForConversion(&hadc1, 10);
     * uint32_t raw_vbus  = HAL_ADC_GetValue(&hadc1);
     * HAL_ADC_PollForConversion(&hadc1, 10);
     * uint32_t raw_icoil = HAL_ADC_GetValue(&hadc1);
     * HAL_ADC_PollForConversion(&hadc1, 10);
     * uint32_t raw_temp  = HAL_ADC_GetValue(&hadc1);
     * HAL_ADC_Stop(&hadc1);
     */

    /* 此处使用占位原始值，移植时替换为真实读数 */
    uint32_t raw_vbus  = 0U;
    uint32_t raw_icoil = 0U;
    uint32_t raw_temp  = 0U;

    result->vbus_mv  = mv_to_vbus(raw_to_mv(raw_vbus));
    result->icoil_ma = mv_to_current_ma(raw_to_mv(raw_icoil));
    result->temp_c   = raw_to_temp_c(raw_temp);
    result->valid    = true;

    s_last_result = *result;
}

uint32_t ADC_GetVbusMv(void)
{
    return s_last_result.vbus_mv;
}

uint32_t ADC_GetIcoilMa(void)
{
    return s_last_result.icoil_ma;
}

int32_t ADC_GetTempC(void)
{
    return s_last_result.temp_c;
}

uint32_t ADC_OversampleVbus(uint8_t samples)
{
    if (samples == 0U) {
        return 0U;
    }
    uint32_t sum = 0U;
    for (uint8_t i = 0U; i < samples; i++) {
        AdcResult_t r;
        ADC_Sample(&r);
        sum += r.vbus_mv;
    }
    return sum / (uint32_t)samples;
}
