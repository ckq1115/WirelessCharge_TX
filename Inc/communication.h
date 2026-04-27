/**
 * @file    communication.h
 * @brief   无线充电发射端通信模块接口
 *
 * 基于 Qi 标准的反向散射调制 (Backscatter Modulation) 通信:
 * 接收端通过周期性改变线圈负载，发射端检测线圈电流包络变化来
 * 解码数据包。
 *
 * 数据包格式 (Qi):
 *  [前导码 11 位] [报头 1 字节] [消息体 N 字节] [校验 1 字节]
 */

#ifndef COMMUNICATION_H
#define COMMUNICATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 * 消息报头定义 (Qi 规范子集)
 * ============================================================ */
#define COMM_HDR_SIGNAL_STRENGTH    0x01U  /**< 信号强度包 */
#define COMM_HDR_END_POWER_TRANSFER 0x02U  /**< 结束充电包 */
#define COMM_HDR_CONTROL_ERROR      0x03U  /**< 控制误差包 */
#define COMM_HDR_RECEIVED_POWER     0x04U  /**< 已接收功率包 */
#define COMM_HDR_CHARGE_STATUS      0x05U  /**< 充电状态包 */
#define COMM_HDR_POWER_CONTROL_HOLD 0x06U  /**< 功率控制保持包 */
#define COMM_HDR_IDENTIFICATION     0x71U  /**< 接收端识别包 */
#define COMM_HDR_EXTENDED_ID        0x81U  /**< 扩展识别包 */
#define COMM_HDR_CONFIGURATION      0x51U  /**< 配置包 */
#define COMM_HDR_RENEGOTIATE        0x09U  /**< 重新协商包 */

#define COMM_MAX_PAYLOAD_BYTES      25U    /**< 最大消息体长度 */

/**
 * @brief 通信数据包结构体
 */
typedef struct {
    uint8_t  header;                         /**< 报头字节 */
    uint8_t  payload[COMM_MAX_PAYLOAD_BYTES]; /**< 消息体 */
    uint8_t  length;                         /**< 消息体有效字节数 */
    uint8_t  checksum;                       /**< 校验字节 (所有字节异或) */
    bool     valid;                          /**< 校验是否通过 */
} CommPacket_t;

/**
 * @brief 接收端识别信息
 */
typedef struct {
    uint8_t  protocol_rev;   /**< 协议版本 */
    uint16_t manufacturer_id; /**< 制造商 ID */
    uint32_t device_id;      /**< 设备 ID */
    uint8_t  power_class;    /**< 功率等级 (单位: 0.5 W) */
} RxIdentity_t;

/**
 * @brief 控制误差包解析结果
 */
typedef struct {
    int8_t   error;          /**< 控制误差 (-128 ~ +127) */
    /* 正值: 要求增大功率; 负值: 要求减小功率 */
} ControlError_t;

/* ────────────────── 公共 API ────────────────── */

/**
 * @brief  初始化通信模块（GPIO、定时器捕获）
 */
void COMM_Init(void);

/**
 * @brief  通信接收 tick，需在定时中断或主循环中高频调用
 *         内部进行位采样和包组装
 */
void COMM_RxTick(void);

/**
 * @brief  尝试从接收缓冲区取出一个完整数据包
 * @param  pkt  输出的数据包
 * @return true 表示取到了有效包，false 表示缓冲区为空或包无效
 */
bool COMM_GetPacket(CommPacket_t *pkt);

/**
 * @brief  解析识别包
 * @param  pkt  已接收的数据包 (header == COMM_HDR_IDENTIFICATION)
 * @param  id   输出的识别信息
 * @return true 表示解析成功
 */
bool COMM_ParseIdentification(const CommPacket_t *pkt, RxIdentity_t *id);

/**
 * @brief  解析控制误差包
 * @param  pkt  已接收的数据包 (header == COMM_HDR_CONTROL_ERROR)
 * @param  ce   输出的控制误差
 * @return true 表示解析成功
 */
bool COMM_ParseControlError(const CommPacket_t *pkt, ControlError_t *ce);

/**
 * @brief  清空接收缓冲区
 */
void COMM_FlushRxBuffer(void);

/**
 * @brief  计算 Qi 数据包校验字节
 * @param  header   报头字节
 * @param  payload  消息体指针
 * @param  length   消息体长度
 * @return 校验字节
 */
uint8_t COMM_CalcChecksum(uint8_t header, const uint8_t *payload, uint8_t length);

#ifdef __cplusplus
}
#endif

#endif /* COMMUNICATION_H */
