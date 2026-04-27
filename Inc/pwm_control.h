/**
 * @file    pwm_control.h
 * @brief   无线充电发射端 PWM 控制接口
 *
 * 提供对谐振线圈驱动 PWM 的配置、启停及频率/占空比动态调整接口。
 * 底层依赖定时器硬件抽象，需在 pwm_control.c 中适配目标平台。
 */

#ifndef PWM_CONTROL_H
#define PWM_CONTROL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief PWM 通道枚举 (半桥/全桥)
 */
typedef enum {
    PWM_CH_HIGH_SIDE = 0,   /**< 上管 PWM */
    PWM_CH_LOW_SIDE  = 1,   /**< 下管 PWM */
    PWM_CH_COUNT
} PwmChannel_t;

/**
 * @brief PWM 控制器上下文
 */
typedef struct {
    uint32_t freq_hz;       /**< 当前工作频率 (Hz) */
    uint8_t  duty_pct;      /**< 当前占空比 (0-100) */
    bool     running;       /**< PWM 输出使能标志 */
} PwmController_t;

/* ────────────────── 公共 API ────────────────── */

/**
 * @brief  初始化 PWM 控制器（配置定时器、GPIO）
 * @param  pwm       指向 PWM 控制器上下文的指针
 * @param  freq_hz   初始频率 (Hz)
 * @param  duty_pct  初始占空比 (0-100)
 */
void PWM_Init(PwmController_t *pwm, uint32_t freq_hz, uint8_t duty_pct);

/**
 * @brief  启动 PWM 输出（使能谐振线圈驱动）
 * @param  pwm  指向 PWM 控制器上下文的指针
 */
void PWM_Start(PwmController_t *pwm);

/**
 * @brief  停止 PWM 输出（关闭谐振线圈驱动）
 * @param  pwm  指向 PWM 控制器上下文的指针
 */
void PWM_Stop(PwmController_t *pwm);

/**
 * @brief  动态调整 PWM 频率
 * @param  pwm      指向 PWM 控制器上下文的指针
 * @param  freq_hz  目标频率 (Hz)，超出范围则截断到 [MIN, MAX]
 */
void PWM_SetFrequency(PwmController_t *pwm, uint32_t freq_hz);

/**
 * @brief  动态调整 PWM 占空比
 * @param  pwm      指向 PWM 控制器上下文的指针
 * @param  duty_pct 目标占空比 (0-100)
 */
void PWM_SetDutyCycle(PwmController_t *pwm, uint8_t duty_pct);

/**
 * @brief  发送短脉冲（数字 Ping 用）
 * @param  pwm         指向 PWM 控制器上下文的指针
 * @param  duration_ms 脉冲持续时间 (ms)
 */
void PWM_SendPingBurst(PwmController_t *pwm, uint32_t duration_ms);

/**
 * @brief  增大频率一步（降低功率）
 * @param  pwm  指向 PWM 控制器上下文的指针
 */
void PWM_StepFreqUp(PwmController_t *pwm);

/**
 * @brief  降低频率一步（增大功率）
 * @param  pwm  指向 PWM 控制器上下文的指针
 */
void PWM_StepFreqDown(PwmController_t *pwm);

#ifdef __cplusplus
}
#endif

#endif /* PWM_CONTROL_H */
