/**
 * @file    protection.h
 * @brief   无线充电发射端保护模块接口
 *
 * 提供过压 (OVP)、过流 (OCP)、过温 (OTP) 及异物检测 (FOD) 的
 * 检查接口。保护动作触发后通过回调通知上层状态机。
 */

#ifndef PROTECTION_H
#define PROTECTION_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include "state_machine.h"

/**
 * @brief 保护事件回调函数类型
 * @param fault_code  触发的故障码
 */
typedef void (*ProtFaultCallback_t)(TxFaultCode_t fault_code);

/* ────────────────── 公共 API ────────────────── */

/**
 * @brief  初始化保护模块，注册故障回调
 * @param  cb  故障回调函数，传入 NULL 则不注册回调
 */
void PROT_Init(ProtFaultCallback_t cb);

/**
 * @brief  执行全量保护检查 (OVP / OCP / OTP)
 *         需在主循环或定时中断中周期调用（建议 ≤ 1 ms）
 * @param  vbus_mv   当前总线电压 (mV)
 * @param  icoil_ma  当前线圈电流 (mA)
 * @param  temp_c    当前温度 (°C)
 * @return 触发的故障码 (TX_FAULT_NONE 表示无故障)
 */
TxFaultCode_t PROT_Check(uint32_t vbus_mv, uint32_t icoil_ma, int32_t temp_c);

/**
 * @brief  异物检测 (FOD) 检查
 *         比较发射端输出功率与接收端上报的已接收功率，差值超过
 *         阈值则认为存在异物。
 * @param  tx_power_mw   发射端估算输出功率 (mW)
 * @param  rx_power_mw   接收端上报已接收功率 (mW)
 * @param  threshold_mw  损耗阈值 (mW)
 * @return true 表示检测到异物
 */
bool PROT_CheckFOD(uint32_t tx_power_mw, uint32_t rx_power_mw,
                   uint32_t threshold_mw);

/**
 * @brief  查询当前是否处于保护状态
 * @return true 表示有未清除的保护
 */
bool PROT_IsActive(void);

/**
 * @brief  手动清除保护状态（一般在故障恢复阶段调用）
 */
void PROT_Clear(void);

#ifdef __cplusplus
}
#endif

#endif /* PROTECTION_H */
