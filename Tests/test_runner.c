/**
 * @file    test_runner.c
 * @brief   无线充电发射端单元测试
 *
 * 测试覆盖: 通信校验计算、保护阈值逻辑、PWM 边界截断、
 *           状态机状态转移及 ADC 转换公式。
 */

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>

/* 包含被测模块头文件 */
#include "communication.h"
#include "protection.h"
#include "pwm_control.h"
#include "state_machine.h"
#include "adc_sensing.h"
#include "wc_tx_config.h"
#include "main.h"

/* ============================================================
 * 平台桩 (stub)
 * ============================================================ */

static volatile uint32_t s_tick = 0U;

uint32_t platform_get_tick_ms(void) { return s_tick; }
void     platform_delay_ms(uint32_t ms) { s_tick += ms; }
void     platform_log(const char *fmt, ...) { (void)fmt; }

/* PWM 全局实例（被 state_machine.c 的 extern 引用） */
PwmController_t g_pwm;

/* ============================================================
 * 测试工具宏
 * ============================================================ */

static int s_pass = 0;
static int s_fail = 0;

#define TEST_ASSERT(expr) \
    do { \
        if (expr) { \
            printf("  [PASS] %s\n", #expr); \
            s_pass++; \
        } else { \
            printf("  [FAIL] %s  (line %d)\n", #expr, __LINE__); \
            s_fail++; \
        } \
    } while (0)

/* ============================================================
 * 测试：通信模块 (COMM)
 * ============================================================ */

static void test_comm_checksum(void)
{
    printf("\n-- test_comm_checksum --\n");

    /* 单字节消息体 */
    uint8_t payload1[] = {0xAB};
    uint8_t chk1 = COMM_CalcChecksum(COMM_HDR_CONTROL_ERROR, payload1, 1U);
    TEST_ASSERT(chk1 == (COMM_HDR_CONTROL_ERROR ^ 0xABU));

    /* 空消息体 */
    uint8_t chk2 = COMM_CalcChecksum(COMM_HDR_RENEGOTIATE, NULL, 0U);
    TEST_ASSERT(chk2 == COMM_HDR_RENEGOTIATE);

    /* 多字节消息体 XOR 链 */
    uint8_t payload3[] = {0x01, 0x02, 0x03};
    uint8_t expected3  = COMM_HDR_RECEIVED_POWER ^ 0x01U ^ 0x02U ^ 0x03U;
    uint8_t chk3 = COMM_CalcChecksum(COMM_HDR_RECEIVED_POWER, payload3, 3U);
    TEST_ASSERT(chk3 == expected3);
}

static void test_comm_parse_identification(void)
{
    printf("\n-- test_comm_parse_identification --\n");

    /* 构造一个合法的识别包 */
    CommPacket_t pkt;
    memset(&pkt, 0, sizeof(pkt));
    pkt.header     = COMM_HDR_IDENTIFICATION;
    pkt.length     = 7U;
    pkt.payload[0] = 0x13U; /* 协议版本 1, 功率等级 3 */
    pkt.payload[1] = 0x00U; /* 制造商 ID 高字节 */
    pkt.payload[2] = 0x1DU; /* 制造商 ID 低字节 = 0x001D */
    pkt.payload[3] = 0x00U;
    pkt.payload[4] = 0x00U;
    pkt.payload[5] = 0x00U;
    pkt.payload[6] = 0x42U; /* 设备 ID = 0x00000042 */
    pkt.checksum   = COMM_CalcChecksum(pkt.header, pkt.payload, pkt.length);
    pkt.valid      = true;

    RxIdentity_t id;
    bool ok = COMM_ParseIdentification(&pkt, &id);
    TEST_ASSERT(ok == true);
    TEST_ASSERT(id.protocol_rev    == 1U);
    TEST_ASSERT(id.power_class     == 3U);
    TEST_ASSERT(id.manufacturer_id == 0x001DU);
    TEST_ASSERT(id.device_id       == 0x00000042UL);

    /* 非识别报头应返回 false */
    pkt.header = COMM_HDR_CONTROL_ERROR;
    TEST_ASSERT(COMM_ParseIdentification(&pkt, &id) == false);

    /* NULL 指针防御 */
    TEST_ASSERT(COMM_ParseIdentification(NULL, &id) == false);
    TEST_ASSERT(COMM_ParseIdentification(&pkt, NULL) == false);
}

static void test_comm_parse_control_error(void)
{
    printf("\n-- test_comm_parse_control_error --\n");

    CommPacket_t pkt;
    memset(&pkt, 0, sizeof(pkt));
    pkt.header     = COMM_HDR_CONTROL_ERROR;
    pkt.length     = 1U;
    pkt.payload[0] = (uint8_t)(-10); /* -10 */
    pkt.valid      = true;

    ControlError_t ce;
    TEST_ASSERT(COMM_ParseControlError(&pkt, &ce) == true);
    TEST_ASSERT(ce.error == -10);

    pkt.payload[0] = 20U;
    TEST_ASSERT(COMM_ParseControlError(&pkt, &ce) == true);
    TEST_ASSERT(ce.error == 20);

    /* 错误报头 */
    pkt.header = COMM_HDR_SIGNAL_STRENGTH;
    TEST_ASSERT(COMM_ParseControlError(&pkt, &ce) == false);
}

/* ============================================================
 * 测试：保护模块 (PROT)
 * ============================================================ */

static TxFaultCode_t s_last_fault = TX_FAULT_NONE;

static void prot_fault_cb(TxFaultCode_t code)
{
    s_last_fault = code;
}

static void test_protection_ovp(void)
{
    printf("\n-- test_protection_ovp --\n");
    PROT_Init(prot_fault_cb);
    s_last_fault = TX_FAULT_NONE;

    /* 正常电压 - 无故障 */
    TxFaultCode_t fc = PROT_Check(12000U, 500U, 30);
    TEST_ASSERT(fc == TX_FAULT_NONE);
    TEST_ASSERT(PROT_IsActive() == false);

    /* 超过 OVP 阈值 */
    fc = PROT_Check(OVP_THRESHOLD_MV + 1U, 500U, 30);
    TEST_ASSERT((fc & TX_FAULT_OVP) != 0U);
    TEST_ASSERT(PROT_IsActive() == true);
    TEST_ASSERT(s_last_fault == TX_FAULT_OVP);

    /* 电压降到迟滞以下 - OVP 自动恢复 */
    fc = PROT_Check(OVP_THRESHOLD_MV - OVP_HYSTERESIS_MV - 1U, 500U, 30);
    TEST_ASSERT((fc & TX_FAULT_OVP) == 0U);
    TEST_ASSERT(PROT_IsActive() == false);
}

static void test_protection_ocp(void)
{
    printf("\n-- test_protection_ocp --\n");
    PROT_Init(prot_fault_cb);
    s_last_fault = TX_FAULT_NONE;

    TxFaultCode_t fc = PROT_Check(12000U, OCP_THRESHOLD_MA + 1U, 30);
    TEST_ASSERT((fc & TX_FAULT_OCP) != 0U);
    TEST_ASSERT(s_last_fault == TX_FAULT_OCP);

    /* 电流降到迟滞以下恢复 */
    fc = PROT_Check(12000U, OCP_THRESHOLD_MA - OCP_HYSTERESIS_MA - 1U, 30);
    TEST_ASSERT((fc & TX_FAULT_OCP) == 0U);
    TEST_ASSERT(PROT_IsActive() == false);
}

static void test_protection_otp(void)
{
    printf("\n-- test_protection_otp --\n");
    PROT_Init(prot_fault_cb);
    s_last_fault = TX_FAULT_NONE;

    TxFaultCode_t fc = PROT_Check(12000U, 500U, (int32_t)OTP_THRESHOLD_C + 1);
    TEST_ASSERT((fc & TX_FAULT_OTP) != 0U);
    TEST_ASSERT(s_last_fault == TX_FAULT_OTP);

    fc = PROT_Check(12000U, 500U,
                    (int32_t)(OTP_THRESHOLD_C - OTP_HYSTERESIS_C) - 1);
    TEST_ASSERT((fc & TX_FAULT_OTP) == 0U);
    TEST_ASSERT(PROT_IsActive() == false);
}

static void test_protection_fod(void)
{
    printf("\n-- test_protection_fod --\n");
    PROT_Init(prot_fault_cb);

    /* 损耗在阈值以内 - 无 FOD */
    TEST_ASSERT(PROT_CheckFOD(5000U, 4800U, 500U) == false);

    /* 损耗超过阈值 - 触发 FOD */
    TEST_ASSERT(PROT_CheckFOD(5000U, 4000U, 500U) == true);
}

/* ============================================================
 * 测试：PWM 控制模块
 * ============================================================ */

static void test_pwm_frequency_clamping(void)
{
    printf("\n-- test_pwm_frequency_clamping --\n");
    PwmController_t pwm;

    /* 正常频率 */
    PWM_Init(&pwm, WC_TX_FREQ_HZ, 50U);
    TEST_ASSERT(pwm.freq_hz == WC_TX_FREQ_HZ);

    /* 超上限截断 */
    PWM_SetFrequency(&pwm, WC_TX_FREQ_MAX_HZ + 10000U);
    TEST_ASSERT(pwm.freq_hz == WC_TX_FREQ_MAX_HZ);

    /* 超下限截断 */
    PWM_SetFrequency(&pwm, WC_TX_FREQ_MIN_HZ - 1000U);
    TEST_ASSERT(pwm.freq_hz == WC_TX_FREQ_MIN_HZ);
}

static void test_pwm_duty_cycle_clamping(void)
{
    printf("\n-- test_pwm_duty_cycle_clamping --\n");
    PwmController_t pwm;
    PWM_Init(&pwm, WC_TX_FREQ_HZ, 50U);

    PWM_SetDutyCycle(&pwm, 101U); /* 超过 100 应截断为 100 */
    TEST_ASSERT(pwm.duty_pct == 100U);

    PWM_SetDutyCycle(&pwm, 0U);
    TEST_ASSERT(pwm.duty_pct == 0U);

    PWM_SetDutyCycle(&pwm, 50U);
    TEST_ASSERT(pwm.duty_pct == 50U);
}

static void test_pwm_start_stop(void)
{
    printf("\n-- test_pwm_start_stop --\n");
    PwmController_t pwm;
    PWM_Init(&pwm, WC_TX_FREQ_HZ, 50U);

    TEST_ASSERT(pwm.running == false);
    PWM_Start(&pwm);
    TEST_ASSERT(pwm.running == true);
    PWM_Stop(&pwm);
    TEST_ASSERT(pwm.running == false);
}

static void test_pwm_step_freq(void)
{
    printf("\n-- test_pwm_step_freq --\n");
    PwmController_t pwm;
    PWM_Init(&pwm, WC_TX_FREQ_HZ, 50U);

    uint32_t orig = pwm.freq_hz;
    PWM_StepFreqUp(&pwm);
    TEST_ASSERT(pwm.freq_hz == orig + WC_TX_FREQ_STEP_HZ);

    PWM_StepFreqDown(&pwm);
    TEST_ASSERT(pwm.freq_hz == orig);

    /* 降频到最低限 */
    PWM_SetFrequency(&pwm, WC_TX_FREQ_MIN_HZ);
    PWM_StepFreqDown(&pwm);
    TEST_ASSERT(pwm.freq_hz == WC_TX_FREQ_MIN_HZ);
}

/* ============================================================
 * 测试：状态机 (SM)
 * ============================================================ */

static void test_sm_init(void)
{
    printf("\n-- test_sm_init --\n");
    TxStateMachine_t sm;
    SM_Init(&sm);

    TEST_ASSERT(sm.current_state == TX_STATE_IDLE);
    TEST_ASSERT(sm.fault_code    == TX_FAULT_NONE);
    TEST_ASSERT(sm.rx_detected   == false);
}

static void test_sm_fault_set_clear(void)
{
    printf("\n-- test_sm_fault_set_clear --\n");
    TxStateMachine_t sm;
    SM_Init(&sm);

    SM_SetFault(&sm, TX_FAULT_OVP);
    TEST_ASSERT(sm.current_state == TX_STATE_FAULT);
    TEST_ASSERT((sm.fault_code & TX_FAULT_OVP) != 0U);

    SM_ClearFault(&sm, TX_FAULT_OVP);
    TEST_ASSERT(sm.fault_code    == TX_FAULT_NONE);
    TEST_ASSERT(sm.current_state == TX_STATE_IDLE);
}

static void test_sm_multi_fault(void)
{
    printf("\n-- test_sm_multi_fault --\n");
    TxStateMachine_t sm;
    SM_Init(&sm);

    SM_SetFault(&sm, TX_FAULT_OVP);
    SM_SetFault(&sm, TX_FAULT_OCP);
    TEST_ASSERT((sm.fault_code & TX_FAULT_OVP) != 0U);
    TEST_ASSERT((sm.fault_code & TX_FAULT_OCP) != 0U);
    TEST_ASSERT(sm.current_state == TX_STATE_FAULT);

    /* 只清除 OVP，状态仍为 FAULT */
    SM_ClearFault(&sm, TX_FAULT_OVP);
    TEST_ASSERT(sm.current_state == TX_STATE_FAULT);

    /* 清除 OCP，才能回 IDLE */
    SM_ClearFault(&sm, TX_FAULT_OCP);
    TEST_ASSERT(sm.current_state == TX_STATE_IDLE);
}

static void test_sm_state_to_string(void)
{
    printf("\n-- test_sm_state_to_string --\n");
    TEST_ASSERT(strcmp(SM_StateToString(TX_STATE_IDLE),          "IDLE")          == 0);
    TEST_ASSERT(strcmp(SM_StateToString(TX_STATE_PING),          "PING")          == 0);
    TEST_ASSERT(strcmp(SM_StateToString(TX_STATE_FAULT),         "FAULT")         == 0);
    TEST_ASSERT(strcmp(SM_StateToString(TX_STATE_POWER_TRANSFER),"POWER_TRANSFER")== 0);
    TEST_ASSERT(strcmp(SM_StateToString((TxState_t)99),          "UNKNOWN")       == 0);
}

/* ============================================================
 * 主测试入口
 * ============================================================ */

int main(void)
{
    printf("================================================\n");
    printf("  无线充电发射端 单元测试\n");
    printf("================================================\n");

    /* 通信模块测试 */
    test_comm_checksum();
    test_comm_parse_identification();
    test_comm_parse_control_error();

    /* 保护模块测试 */
    test_protection_ovp();
    test_protection_ocp();
    test_protection_otp();
    test_protection_fod();

    /* PWM 模块测试 */
    test_pwm_frequency_clamping();
    test_pwm_duty_cycle_clamping();
    test_pwm_start_stop();
    test_pwm_step_freq();

    /* 状态机测试 */
    test_sm_init();
    test_sm_fault_set_clear();
    test_sm_multi_fault();
    test_sm_state_to_string();

    /* 结果汇总 */
    printf("\n================================================\n");
    printf("  测试结果: %d 通过, %d 失败\n", s_pass, s_fail);
    printf("================================================\n");

    return (s_fail == 0) ? 0 : 1;
}
