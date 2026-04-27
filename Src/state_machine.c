/**
 * @file    state_machine.c
 * @brief   无线充电发射端状态机实现
 */

#include "state_machine.h"
#include "pwm_control.h"
#include "communication.h"
#include "protection.h"
#include "wc_tx_config.h"
#include "main.h"

#include <string.h>

/* ────────────────── 内部声明 ────────────────── */

static void sm_enter_idle(TxStateMachine_t *sm);
static void sm_enter_ping(TxStateMachine_t *sm);
static void sm_enter_identification(TxStateMachine_t *sm);
static void sm_enter_configuration(TxStateMachine_t *sm);
static void sm_enter_power_transfer(TxStateMachine_t *sm);
static void sm_enter_fault(TxStateMachine_t *sm);

static void sm_handle_idle(TxStateMachine_t *sm);
static void sm_handle_ping(TxStateMachine_t *sm);
static void sm_handle_identification(TxStateMachine_t *sm);
static void sm_handle_configuration(TxStateMachine_t *sm);
static void sm_handle_power_transfer(TxStateMachine_t *sm);
static void sm_handle_fault(TxStateMachine_t *sm);

static void sm_transition(TxStateMachine_t *sm, TxState_t next);

/* ────────────────── 外部引用（模块实例由 main.c 创建） ────────────────── */
extern PwmController_t g_pwm;

/* ────────────────── 公共 API 实现 ────────────────── */

void SM_Init(TxStateMachine_t *sm)
{
    memset(sm, 0, sizeof(*sm));
    sm->current_state  = TX_STATE_IDLE;
    sm->prev_state     = TX_STATE_IDLE;
    sm->fault_code     = TX_FAULT_NONE;
    sm->state_enter_ms = PLATFORM_GET_TICK_MS();
    PLATFORM_LOG("[SM] 初始化完成，进入 IDLE 状态\r\n");
}

void SM_Tick(TxStateMachine_t *sm)
{
    switch (sm->current_state) {
        case TX_STATE_IDLE:           sm_handle_idle(sm);           break;
        case TX_STATE_PING:           sm_handle_ping(sm);           break;
        case TX_STATE_IDENTIFICATION: sm_handle_identification(sm); break;
        case TX_STATE_CONFIGURATION:  sm_handle_configuration(sm);  break;
        case TX_STATE_POWER_TRANSFER: sm_handle_power_transfer(sm); break;
        case TX_STATE_FAULT:          sm_handle_fault(sm);          break;
        default:
            PLATFORM_LOG("[SM] 未知状态 %d，复位到 IDLE\r\n", sm->current_state);
            sm_transition(sm, TX_STATE_IDLE);
            break;
    }
}

void SM_SetFault(TxStateMachine_t *sm, TxFaultCode_t code)
{
    sm->fault_code |= code;
    if (sm->current_state != TX_STATE_FAULT) {
        PLATFORM_LOG("[SM] 故障触发: 0x%02X\r\n", (unsigned)code);
        sm_transition(sm, TX_STATE_FAULT);
    }
}

void SM_ClearFault(TxStateMachine_t *sm, TxFaultCode_t code)
{
    sm->fault_code &= (TxFaultCode_t)(~(uint32_t)code);
    if (sm->fault_code == TX_FAULT_NONE && sm->current_state == TX_STATE_FAULT) {
        PLATFORM_LOG("[SM] 故障已清除，回到 IDLE\r\n");
        sm_transition(sm, TX_STATE_IDLE);
    }
}

const char *SM_StateToString(TxState_t state)
{
    static const char * const names[TX_STATE_COUNT] = {
        "IDLE", "PING", "IDENTIFICATION", "CONFIGURATION",
        "POWER_TRANSFER", "FAULT"
    };
    if ((uint32_t)state < TX_STATE_COUNT) {
        return names[(uint32_t)state];
    }
    return "UNKNOWN";
}

/* ────────────────── 状态转移 ────────────────── */

static void sm_transition(TxStateMachine_t *sm, TxState_t next)
{
    PLATFORM_LOG("[SM] %s -> %s\r\n",
                 SM_StateToString(sm->current_state),
                 SM_StateToString(next));
    sm->prev_state     = sm->current_state;
    sm->current_state  = next;
    sm->state_enter_ms = PLATFORM_GET_TICK_MS();

    switch (next) {
        case TX_STATE_IDLE:           sm_enter_idle(sm);           break;
        case TX_STATE_PING:           sm_enter_ping(sm);           break;
        case TX_STATE_IDENTIFICATION: sm_enter_identification(sm); break;
        case TX_STATE_CONFIGURATION:  sm_enter_configuration(sm);  break;
        case TX_STATE_POWER_TRANSFER: sm_enter_power_transfer(sm); break;
        case TX_STATE_FAULT:          sm_enter_fault(sm);          break;
        default:                      break;
    }
}

/* ────────────────── 状态进入动作 ────────────────── */

static void sm_enter_idle(TxStateMachine_t *sm)
{
    PWM_Stop(&g_pwm);
    sm->rx_detected      = false;
    sm->rx_identified    = false;
    sm->negotiation_done = false;
    sm->charge_complete  = false;
    sm->ping_count       = 0;
    COMM_FlushRxBuffer();
}

static void sm_enter_ping(TxStateMachine_t *sm)
{
    sm->rx_detected   = false;
    sm->rx_identified = false;
    COMM_FlushRxBuffer();
    /* 发送数字 Ping 脉冲 */
    PWM_SendPingBurst(&g_pwm, PING_BURST_DURATION_MS);
    sm->ping_count++;
    PLATFORM_LOG("[SM] 发送第 %lu 次 Ping\r\n", (unsigned long)sm->ping_count);
}

static void sm_enter_identification(TxStateMachine_t *sm)
{
    (void)sm;
    /* 维持连续 PWM，等待接收端发送识别包 */
    PWM_Start(&g_pwm);
}

static void sm_enter_configuration(TxStateMachine_t *sm)
{
    /* 维持 PWM，等待接收端发送配置包 */
    (void)sm;
}

static void sm_enter_power_transfer(TxStateMachine_t *sm)
{
    (void)sm;
    PLATFORM_LOG("[SM] 进入功率传输阶段\r\n");
}

static void sm_enter_fault(TxStateMachine_t *sm)
{
    PWM_Stop(&g_pwm);
    PLATFORM_LOG("[SM] 进入故障状态，故障码: 0x%02X\r\n",
                 (unsigned)sm->fault_code);
}

/* ────────────────── 状态处理 ────────────────── */

static void sm_handle_idle(TxStateMachine_t *sm)
{
    uint32_t now = PLATFORM_GET_TICK_MS();
    /* IDLE 停留 500 ms 后开始 Ping */
    if ((now - sm->state_enter_ms) >= PING_INTERVAL_MS) {
        sm_transition(sm, TX_STATE_PING);
    }
}

static void sm_handle_ping(TxStateMachine_t *sm)
{
    uint32_t now = PLATFORM_GET_TICK_MS();

    /* 检查是否收到信号强度包（接收端响应 Ping 的第一个包） */
    CommPacket_t pkt;
    if (COMM_GetPacket(&pkt)) {
        if (pkt.header == COMM_HDR_SIGNAL_STRENGTH) {
            PLATFORM_LOG("[SM] 检测到接收端，信号强度: %d\r\n",
                         (int)pkt.payload[0]);
            sm->rx_detected = true;
            sm_transition(sm, TX_STATE_IDENTIFICATION);
            return;
        }
    }

    /* Ping 超时 -> 继续 Ping */
    if ((now - sm->state_enter_ms) >= PING_TIMEOUT_MS) {
        PLATFORM_LOG("[SM] Ping 超时，重新 Ping\r\n");
        sm_transition(sm, TX_STATE_PING);
    }
}

static void sm_handle_identification(TxStateMachine_t *sm)
{
    uint32_t now = PLATFORM_GET_TICK_MS();

    CommPacket_t pkt;
    if (COMM_GetPacket(&pkt)) {
        if (pkt.header == COMM_HDR_IDENTIFICATION ||
            pkt.header == COMM_HDR_EXTENDED_ID) {
            RxIdentity_t id;
            if (COMM_ParseIdentification(&pkt, &id)) {
                PLATFORM_LOG("[SM] 接收端识别成功: 厂商 0x%04X, 设备 0x%08lX\r\n",
                             (unsigned)id.manufacturer_id,
                             (unsigned long)id.device_id);
                sm->rx_identified = true;
                sm_transition(sm, TX_STATE_CONFIGURATION);
                return;
            }
        }
    }

    /* 识别超时 -> 回到 PING */
    if ((now - sm->state_enter_ms) >= SM_IDENTIFICATION_TIMEOUT_MS) {
        PLATFORM_LOG("[SM] 识别超时，重新 Ping\r\n");
        sm_transition(sm, TX_STATE_PING);
    }
}

static void sm_handle_configuration(TxStateMachine_t *sm)
{
    uint32_t now = PLATFORM_GET_TICK_MS();

    CommPacket_t pkt;
    if (COMM_GetPacket(&pkt)) {
        if (pkt.header == COMM_HDR_CONFIGURATION) {
            PLATFORM_LOG("[SM] 收到配置包，协商完成\r\n");
            sm->negotiation_done = true;
            sm_transition(sm, TX_STATE_POWER_TRANSFER);
            return;
        }
    }

    /* 配置超时 -> 回到 PING */
    if ((now - sm->state_enter_ms) >= SM_CONFIG_TIMEOUT_MS) {
        PLATFORM_LOG("[SM] 配置超时，重新 Ping\r\n");
        sm_transition(sm, TX_STATE_PING);
    }
}

static void sm_handle_power_transfer(TxStateMachine_t *sm)
{
    CommPacket_t pkt;

    if (!COMM_GetPacket(&pkt)) {
        return; /* 无新包，继续等待 */
    }

    switch (pkt.header) {
        case COMM_HDR_CONTROL_ERROR: {
            ControlError_t ce;
            if (COMM_ParseControlError(&pkt, &ce)) {
                /* 根据误差调节发射频率：正误差降频(升功率), 负误差升频(降功率) */
                if (ce.error > 0) {
                    PWM_StepFreqDown(&g_pwm);
                } else if (ce.error < 0) {
                    PWM_StepFreqUp(&g_pwm);
                }
            }
            break;
        }
        case COMM_HDR_END_POWER_TRANSFER:
            PLATFORM_LOG("[SM] 接收端请求结束充电\r\n");
            sm->charge_complete = true;
            sm_transition(sm, TX_STATE_IDLE);
            break;
        case COMM_HDR_CHARGE_STATUS:
            /* payload[0]: 充电状态字节 */
            PLATFORM_LOG("[SM] 充电状态: 0x%02X\r\n", (unsigned)pkt.payload[0]);
            break;
        default:
            break;
    }
}

static void sm_handle_fault(TxStateMachine_t *sm)
{
    uint32_t now = PLATFORM_GET_TICK_MS();
    /* 等待恢复时间后尝试清除软件故障并回到 IDLE */
    if ((now - sm->state_enter_ms) >= SM_FAULT_RECOVERY_MS) {
        /* 硬件故障 (OVP/OCP/OTP) 需要外部条件恢复后才能清除 */
        if (sm->fault_code == TX_FAULT_COMM_TIMEOUT ||
            sm->fault_code == TX_FAULT_PING_TIMEOUT) {
            SM_ClearFault(sm, sm->fault_code);
        }
    }
}
