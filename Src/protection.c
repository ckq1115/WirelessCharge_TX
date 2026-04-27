/**
 * @file    protection.c
 * @brief   无线充电发射端保护模块实现
 *
 * 实现 OVP (过压)、OCP (过流)、OTP (过温)、FOD (异物检测) 逻辑。
 * 所有保护均采用带迟滞的双阈值比较器，避免在边界附近频繁触发。
 */

#include "protection.h"
#include "wc_tx_config.h"
#include "main.h"

#include <stddef.h>

/* ────────────────── 内部状态 ────────────────── */

static ProtFaultCallback_t s_fault_cb  = NULL;
static bool                s_active    = false;
static TxFaultCode_t       s_fault_reg = TX_FAULT_NONE;

/* ────────────────── 内部工具 ────────────────── */

/**
 * @brief  触发一条保护并调用回调
 */
static void trigger_fault(TxFaultCode_t code)
{
    if ((s_fault_reg & code) == 0U) {
        s_fault_reg |= code;
        s_active = true;
        PLATFORM_LOG("[PROT] 保护触发: 0x%02X\r\n", (unsigned)code);
        if (s_fault_cb != NULL) {
            s_fault_cb(code);
        }
    }
}

/* ────────────────── 公共 API 实现 ────────────────── */

void PROT_Init(ProtFaultCallback_t cb)
{
    s_fault_cb  = cb;
    s_active    = false;
    s_fault_reg = TX_FAULT_NONE;
    PLATFORM_LOG("[PROT] 保护模块初始化完成\r\n");
}

TxFaultCode_t PROT_Check(uint32_t vbus_mv, uint32_t icoil_ma, int32_t temp_c)
{
    TxFaultCode_t triggered = TX_FAULT_NONE;

    /* ── OVP 检查 ── */
    if (vbus_mv >= OVP_THRESHOLD_MV) {
        trigger_fault(TX_FAULT_OVP);
        triggered |= TX_FAULT_OVP;
    } else if ((s_fault_reg & TX_FAULT_OVP) != 0U &&
               vbus_mv < (OVP_THRESHOLD_MV - OVP_HYSTERESIS_MV)) {
        /* 电压降到迟滞以下，自动清除 OVP */
        s_fault_reg &= (TxFaultCode_t)(~(uint32_t)TX_FAULT_OVP);
        if (s_fault_reg == TX_FAULT_NONE) {
            s_active = false;
        }
        PLATFORM_LOG("[PROT] OVP 恢复\r\n");
    }

    /* ── OCP 检查 ── */
    if (icoil_ma >= OCP_THRESHOLD_MA) {
        trigger_fault(TX_FAULT_OCP);
        triggered |= TX_FAULT_OCP;
    } else if ((s_fault_reg & TX_FAULT_OCP) != 0U &&
               icoil_ma < (OCP_THRESHOLD_MA - OCP_HYSTERESIS_MA)) {
        s_fault_reg &= (TxFaultCode_t)(~(uint32_t)TX_FAULT_OCP);
        if (s_fault_reg == TX_FAULT_NONE) {
            s_active = false;
        }
        PLATFORM_LOG("[PROT] OCP 恢复\r\n");
    }

    /* ── OTP 检查 ── */
    if (temp_c >= (int32_t)OTP_THRESHOLD_C) {
        trigger_fault(TX_FAULT_OTP);
        triggered |= TX_FAULT_OTP;
    } else if ((s_fault_reg & TX_FAULT_OTP) != 0U &&
               temp_c < (int32_t)(OTP_THRESHOLD_C - OTP_HYSTERESIS_C)) {
        s_fault_reg &= (TxFaultCode_t)(~(uint32_t)TX_FAULT_OTP);
        if (s_fault_reg == TX_FAULT_NONE) {
            s_active = false;
        }
        PLATFORM_LOG("[PROT] OTP 恢复\r\n");
    }

    return triggered;
}

bool PROT_CheckFOD(uint32_t tx_power_mw, uint32_t rx_power_mw,
                   uint32_t threshold_mw)
{
    uint32_t loss_mw = (tx_power_mw > rx_power_mw)
                     ? (tx_power_mw - rx_power_mw)
                     : 0U;

    if (loss_mw > threshold_mw) {
        PLATFORM_LOG("[PROT] FOD: 功率损耗 %lu mW 超过阈值 %lu mW\r\n",
                     (unsigned long)loss_mw, (unsigned long)threshold_mw);
        trigger_fault(TX_FAULT_FOD);
        return true;
    }
    return false;
}

bool PROT_IsActive(void)
{
    return s_active;
}

void PROT_Clear(void)
{
    s_fault_reg = TX_FAULT_NONE;
    s_active    = false;
    PLATFORM_LOG("[PROT] 保护状态已清除\r\n");
}
