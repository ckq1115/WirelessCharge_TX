/**
 * @file    communication.c
 * @brief   无线充电发射端通信模块实现
 *
 * 基于 Qi 标准的反向散射调制解调:
 *   - 接收端通过周期性切换负载，在线圈电流上叠加调制包络
 *   - 发射端通过 ADC 高速采样线圈电流，检测包络变化来解码比特流
 *   - 数据速率 2 kbps，双相位移键控 (Bi-phase / Manchester)
 *
 * 简化实现说明:
 *   本文件实现完整的数据包收发状态机和校验逻辑。
 *   底层位采样依赖定时器捕获中断，需在 ISR 中调用 COMM_RxTick()。
 */

#include "communication.h"
#include "wc_tx_config.h"
#include "main.h"

#include <string.h>

/* ────────────────── 内部常量 ────────────────── */

#define RX_BUF_SIZE     8U      /* 环形缓冲区可存放的最大完整包数 */
#define PREAMBLE_MASK   0x7FFU  /* 11 位前导码掩码 */
#define PREAMBLE_VAL    0x7FFU  /* 有效前导码: 11 个连续 1 */

/* ────────────────── 接收状态机 ────────────────── */

typedef enum {
    RX_SM_PREAMBLE = 0, /**< 等待前导码 */
    RX_SM_HEADER,       /**< 接收报头字节 */
    RX_SM_DATA,         /**< 接收数据字节 */
    RX_SM_CHECKSUM,     /**< 接收校验字节 */
} RxSmState_t;

typedef struct {
    RxSmState_t state;
    uint32_t    preamble_shift;     /**< 移位寄存器（检测前导码） */
    uint8_t     bit_buf;            /**< 当前字节位缓冲 */
    uint8_t     bit_cnt;            /**< 已收到的位数 */
    CommPacket_t cur_pkt;           /**< 正在组装的包 */
    uint8_t     data_idx;           /**< 消息体接收索引 */
    uint32_t    last_bit_ms;        /**< 上次收到有效位的时间戳 */
} RxStateMachine_t;

/* ────────────────── 环形缓冲区 ────────────────── */

typedef struct {
    CommPacket_t buf[RX_BUF_SIZE];
    uint8_t      head;
    uint8_t      tail;
    uint8_t      count;
} RxRingBuf_t;

/* ────────────────── 模块内部状态 ────────────────── */

static RxStateMachine_t s_rx_sm;
static RxRingBuf_t      s_rx_ring;

/* ────────────────── 内部函数 ────────────────── */

static bool ringbuf_push(RxRingBuf_t *rb, const CommPacket_t *pkt)
{
    if (rb->count >= RX_BUF_SIZE) {
        return false; /* 缓冲区满，丢弃最旧包 */
    }
    rb->buf[rb->tail] = *pkt;
    rb->tail = (uint8_t)((rb->tail + 1U) % RX_BUF_SIZE);
    rb->count++;
    return true;
}

static bool ringbuf_pop(RxRingBuf_t *rb, CommPacket_t *pkt)
{
    if (rb->count == 0U) {
        return false;
    }
    *pkt = rb->buf[rb->head];
    rb->head = (uint8_t)((rb->head + 1U) % RX_BUF_SIZE);
    rb->count--;
    return true;
}

/**
 * @brief  推送完整包到环形缓冲区，并验证校验字节
 */
static void push_packet(RxStateMachine_t *rx, CommPacket_t *pkt)
{
    uint8_t expected = COMM_CalcChecksum(pkt->header, pkt->payload, pkt->length);
    pkt->valid = (pkt->checksum == expected);

    if (pkt->valid) {
        ringbuf_push(&s_rx_ring, pkt);
        PLATFORM_LOG("[COMM] 收到有效包: 0x%02X, 长度 %u\r\n",
                     (unsigned)pkt->header, (unsigned)pkt->length);
    } else {
        PLATFORM_LOG("[COMM] 包校验失败 (got 0x%02X, exp 0x%02X)\r\n",
                     (unsigned)pkt->checksum, (unsigned)expected);
    }
    /* 重置接收状态机 */
    memset(&rx->cur_pkt, 0, sizeof(rx->cur_pkt));
    rx->state    = RX_SM_PREAMBLE;
    rx->bit_cnt  = 0U;
    rx->bit_buf  = 0U;
    rx->data_idx = 0U;
}

/**
 * @brief  将一个解码后的比特送入接收状态机
 * @param  rx   接收状态机指针
 * @param  bit  接收到的比特 (0 或 1)
 */
static void rx_sm_push_bit(RxStateMachine_t *rx, uint8_t bit)
    __attribute__((unused));

static void rx_sm_push_bit(RxStateMachine_t *rx, uint8_t bit)
{
    rx->last_bit_ms = PLATFORM_GET_TICK_MS();

    switch (rx->state) {
        /* ── 前导码检测 ── */
        case RX_SM_PREAMBLE:
            rx->preamble_shift = ((rx->preamble_shift << 1U) | (uint32_t)bit)
                                 & PREAMBLE_MASK;
            if (rx->preamble_shift == PREAMBLE_VAL) {
                rx->state   = RX_SM_HEADER;
                rx->bit_cnt = 0U;
                rx->bit_buf = 0U;
            }
            break;

        /* ── 报头字节 ── */
        case RX_SM_HEADER:
            rx->bit_buf = (uint8_t)((rx->bit_buf << 1U) | bit);
            rx->bit_cnt++;
            if (rx->bit_cnt == 8U) {
                rx->cur_pkt.header = rx->bit_buf;
                rx->bit_cnt = 0U;
                rx->bit_buf = 0U;
                /* 根据报头确定消息体长度 */
                switch (rx->cur_pkt.header) {
                    case COMM_HDR_SIGNAL_STRENGTH:
                    case COMM_HDR_END_POWER_TRANSFER:
                    case COMM_HDR_CONTROL_ERROR:
                    case COMM_HDR_CHARGE_STATUS:
                    case COMM_HDR_POWER_CONTROL_HOLD:
                        rx->cur_pkt.length = 1U; break;
                    case COMM_HDR_RECEIVED_POWER:
                        rx->cur_pkt.length = 2U; break;
                    case COMM_HDR_CONFIGURATION:
                        rx->cur_pkt.length = 5U; break;
                    case COMM_HDR_IDENTIFICATION:
                        rx->cur_pkt.length = 7U; break;
                    case COMM_HDR_EXTENDED_ID:
                        rx->cur_pkt.length = 11U; break;
                    case COMM_HDR_RENEGOTIATE:
                        rx->cur_pkt.length = 0U; break;
                    default:
                        /* 未知报头，丢弃此包 */
                        rx->state = RX_SM_PREAMBLE;
                        return;
                }
                rx->data_idx = 0U;
                if (rx->cur_pkt.length > 0U) {
                    rx->state = RX_SM_DATA;
                } else {
                    rx->state = RX_SM_CHECKSUM;
                }
            }
            break;

        /* ── 数据字节 ── */
        case RX_SM_DATA:
            rx->bit_buf = (uint8_t)((rx->bit_buf << 1U) | bit);
            rx->bit_cnt++;
            if (rx->bit_cnt == 8U) {
                if (rx->data_idx < COMM_MAX_PAYLOAD_BYTES) {
                    rx->cur_pkt.payload[rx->data_idx] = rx->bit_buf;
                }
                rx->data_idx++;
                rx->bit_cnt = 0U;
                rx->bit_buf = 0U;
                if (rx->data_idx >= rx->cur_pkt.length) {
                    rx->state = RX_SM_CHECKSUM;
                }
            }
            break;

        /* ── 校验字节 ── */
        case RX_SM_CHECKSUM:
            rx->bit_buf = (uint8_t)((rx->bit_buf << 1U) | bit);
            rx->bit_cnt++;
            if (rx->bit_cnt == 8U) {
                rx->cur_pkt.checksum = rx->bit_buf;
                push_packet(rx, &rx->cur_pkt);
            }
            break;

        default:
            rx->state = RX_SM_PREAMBLE;
            break;
    }
}

/* ────────────────── 公共 API 实现 ────────────────── */

void COMM_Init(void)
{
    memset(&s_rx_sm,   0, sizeof(s_rx_sm));
    memset(&s_rx_ring, 0, sizeof(s_rx_ring));
    s_rx_sm.state = RX_SM_PREAMBLE;

    /*
     * ── 平台相关初始化 ──
     * 配置输入捕获定时器（以 COMM_BIT_RATE_BPS * 8 倍频率采样），
     * 或配置比较器中断来检测电流包络跳变。
     *
     * TIM2 输入捕获示例 (STM32 HAL 伪代码):
     *   htim2.Instance = TIM2;
     *   htim2.Init.Period = (SYSCLK_FREQ_HZ / (COMM_BIT_RATE_BPS * 8)) - 1;
     *   HAL_TIM_IC_Init(&htim2);
     *   HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_2);
     */

    PLATFORM_LOG("[COMM] 初始化完成, 速率 %u bps\r\n",
                 (unsigned)COMM_BIT_RATE_BPS);
}

void COMM_RxTick(void)
{
    /*
     * 在实际平台上，此函数由 ADC 采样完成中断或定时器中断调用。
     * 读取当前电流采样值，与均值比较来决定比特为 0 还是 1，
     * 然后调用 rx_sm_push_bit()。
     *
     * 移植示例:
     *   uint32_t i_now = ADC_GetIcoilMa();
     *   uint8_t bit = (i_now > s_baseline_ma) ? 1U : 0U;
     *   rx_sm_push_bit(&s_rx_sm, bit);
     */

    /* 平台占位：仿真模式下不产生实际比特，仅检测通信超时 */
    uint32_t now = PLATFORM_GET_TICK_MS();
    if (s_rx_sm.state != RX_SM_PREAMBLE &&
        s_rx_sm.last_bit_ms != 0U &&
        (now - s_rx_sm.last_bit_ms) > COMM_RX_TIMEOUT_MS) {
        PLATFORM_LOG("[COMM] 接收超时，复位接收状态机\r\n");
        memset(&s_rx_sm, 0, sizeof(s_rx_sm));
        s_rx_sm.state = RX_SM_PREAMBLE;
    }
}

bool COMM_GetPacket(CommPacket_t *pkt)
{
    return ringbuf_pop(&s_rx_ring, pkt);
}

bool COMM_ParseIdentification(const CommPacket_t *pkt, RxIdentity_t *id)
{
    if (pkt == NULL || id == NULL) {
        return false;
    }
    if (pkt->header != COMM_HDR_IDENTIFICATION &&
        pkt->header != COMM_HDR_EXTENDED_ID) {
        return false;
    }
    if (pkt->length < 7U) {
        return false;
    }

    id->protocol_rev    = (pkt->payload[0] >> 4U) & 0x0FU;
    id->manufacturer_id = (uint16_t)(((uint16_t)pkt->payload[1] << 8U)
                                     | pkt->payload[2]);
    id->device_id       = ((uint32_t)pkt->payload[3] << 24U)
                        | ((uint32_t)pkt->payload[4] << 16U)
                        | ((uint32_t)pkt->payload[5] <<  8U)
                        | (uint32_t)pkt->payload[6];
    id->power_class     = pkt->payload[0] & 0x0FU;
    return true;
}

bool COMM_ParseControlError(const CommPacket_t *pkt, ControlError_t *ce)
{
    if (pkt == NULL || ce == NULL) {
        return false;
    }
    if (pkt->header != COMM_HDR_CONTROL_ERROR || pkt->length < 1U) {
        return false;
    }
    ce->error = (int8_t)pkt->payload[0];
    return true;
}

void COMM_FlushRxBuffer(void)
{
    memset(&s_rx_ring, 0, sizeof(s_rx_ring));
    memset(&s_rx_sm,   0, sizeof(s_rx_sm));
    s_rx_sm.state = RX_SM_PREAMBLE;
}

uint8_t COMM_CalcChecksum(uint8_t header, const uint8_t *payload, uint8_t length)
{
    uint8_t chk = header;
    for (uint8_t i = 0U; i < length; i++) {
        chk ^= payload[i];
    }
    return chk;
}
