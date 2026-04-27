/**
 * @file    adc_sensing.h
 * @brief   无线充电发射端 ADC 采样接口
 *
 * 提供对总线电压 (Vbus)、线圈电流 (Icoil) 及芯片结温 (Tjunction)
 * 的采样、校准和过采样平均接口。
 */

#ifndef ADC_SENSING_H
#define ADC_SENSING_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief ADC 采样结果结构体
 */
typedef struct {
    uint32_t vbus_mv;       /**< 总线电压 (mV) */
    uint32_t icoil_ma;      /**< 线圈电流 (mA) */
    int32_t  temp_c;        /**< 温度传感器读数 (°C) */
    bool     valid;         /**< 采样结果是否有效 */
} AdcResult_t;

/* ────────────────── 公共 API ────────────────── */

/**
 * @brief  初始化 ADC 硬件（时钟、通道、DMA）
 */
void ADC_Init(void);

/**
 * @brief  触发一次同步采样，采样完成后填充 result
 * @param  result  指向结果结构体的指针
 */
void ADC_Sample(AdcResult_t *result);

/**
 * @brief  获取最近一次采样的总线电压 (mV)
 * @return 总线电压 mV
 */
uint32_t ADC_GetVbusMv(void);

/**
 * @brief  获取最近一次采样的线圈电流 (mA)
 * @return 线圈电流 mA
 */
uint32_t ADC_GetIcoilMa(void);

/**
 * @brief  获取最近一次采样的温度 (°C)
 * @return 温度 °C
 */
int32_t ADC_GetTempC(void);

/**
 * @brief  执行 N 次过采样并返回均值 (总线电压，mV)
 * @param  samples  过采样次数
 * @return 均值 mV
 */
uint32_t ADC_OversampleVbus(uint8_t samples);

#ifdef __cplusplus
}
#endif

#endif /* ADC_SENSING_H */
