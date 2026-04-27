/**
 * @file    state_machine.h
 * @brief   无线充电发射端状态机接口
 *
 * 定义发射端工作状态及状态转移函数。
 * 状态转移图:
 *
 *   IDLE ──(启动)──► PING ──(检测到接收端)──► IDENTIFICATION
 *                      ▲                            │
 *                      │                   (收到ID包)▼
 *                      │                    CONFIGURATION
 *                      │                            │
 *                      │                  (协商完成) ▼
 *                      │                   POWER_TRANSFER
 *                      │                            │
 *                      └───────(充电完成/超时)───────┘
 *                                                   │
 *                                     (任意故障)    ▼
 *                                                  FAULT
 */

#ifndef STATE_MACHINE_H
#define STATE_MACHINE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief 发射端工作状态枚举
 */
typedef enum {
    TX_STATE_IDLE            = 0,   /**< 空闲: 系统待机，不发射 */
    TX_STATE_PING            = 1,   /**< Ping: 发送数字 Ping 检测接收端 */
    TX_STATE_IDENTIFICATION  = 2,   /**< 识别: 等待并解析接收端 ID 包 */
    TX_STATE_CONFIGURATION   = 3,   /**< 配置: 与接收端协商功率参数 */
    TX_STATE_POWER_TRANSFER  = 4,   /**< 功率传输: 正常充电 */
    TX_STATE_FAULT           = 5,   /**< 故障: 保护触发或通信超时 */
    TX_STATE_COUNT
} TxState_t;

/**
 * @brief 故障原因枚举
 */
typedef enum {
    TX_FAULT_NONE            = 0x00, /**< 无故障 */
    TX_FAULT_OVP             = 0x01, /**< 过压 */
    TX_FAULT_OCP             = 0x02, /**< 过流 */
    TX_FAULT_OTP             = 0x04, /**< 过温 */
    TX_FAULT_COMM_TIMEOUT    = 0x08, /**< 通信超时 */
    TX_FAULT_FOD             = 0x10, /**< 异物检测 */
    TX_FAULT_PING_TIMEOUT    = 0x20, /**< Ping 超时 (无接收端响应) */
} TxFaultCode_t;

/**
 * @brief 状态机上下文结构体
 */
typedef struct {
    TxState_t    current_state;     /**< 当前状态 */
    TxState_t    prev_state;        /**< 上一个状态 */
    TxFaultCode_t fault_code;       /**< 当前故障码 (可多位或) */
    uint32_t     state_enter_ms;    /**< 进入当前状态的时间戳 (ms) */
    uint32_t     ping_count;        /**< 本次唤醒后已发送的 Ping 次数 */
    bool         rx_detected;       /**< 是否检测到接收端 */
    bool         rx_identified;     /**< 接收端是否已完成识别 */
    bool         negotiation_done;  /**< 功率协商是否完成 */
    bool         charge_complete;   /**< 充电完成标志 */
} TxStateMachine_t;

/* ────────────────── 公共 API ────────────────── */

/**
 * @brief  初始化状态机，进入 IDLE 状态
 * @param  sm  指向状态机上下文的指针
 */
void SM_Init(TxStateMachine_t *sm);

/**
 * @brief  状态机主循环 tick，由主循环每 1 ms 或更短时间调用一次
 * @param  sm  指向状态机上下文的指针
 */
void SM_Tick(TxStateMachine_t *sm);

/**
 * @brief  触发故障，强制进入 FAULT 状态
 * @param  sm    指向状态机上下文的指针
 * @param  code  故障码 (可多位或)
 */
void SM_SetFault(TxStateMachine_t *sm, TxFaultCode_t code);

/**
 * @brief  清除指定故障并尝试恢复
 * @param  sm    指向状态机上下文的指针
 * @param  code  要清除的故障码
 */
void SM_ClearFault(TxStateMachine_t *sm, TxFaultCode_t code);

/**
 * @brief  获取当前状态字符串 (调试用)
 * @param  state  状态枚举值
 * @return 对应的状态名称字符串
 */
const char *SM_StateToString(TxState_t state);

#ifdef __cplusplus
}
#endif

#endif /* STATE_MACHINE_H */
