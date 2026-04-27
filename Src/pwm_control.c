/**
 * @file    pwm_control.c
 * @brief   无线充电发射端 PWM 控制实现
 *
 * 硬件平台: STM32F103 系列 (72 MHz)
 *   - TIM1 用于产生互补 PWM（上管 PA8 / 下管 PB13），带死区插入
 *   - 频率和占空比通过修改 ARR / CCR1 寄存器动态调整
 *
 * 移植说明:
 *   如需移植到其他平台，仅需替换 PWM_Init() 内的底层寄存器操作
 *   即可，上层接口保持不变。
 */

#include "pwm_control.h"
#include "wc_tx_config.h"
#include "main.h"

/* ────────────────── 内部工具 ────────────────── */

/**
 * @brief  将频率 Hz 转换为定时器 ARR 值
 *         ARR = (sysclk / prescaler / freq) - 1
 *         本实现 prescaler = 1，sysclk = SYSCLK_FREQ_HZ
 */
static uint32_t freq_to_arr(uint32_t freq_hz)
{
    if (freq_hz == 0) {
        return 0xFFFFU;
    }
    uint32_t arr = (SYSCLK_FREQ_HZ / freq_hz);
    return (arr > 0U) ? (arr - 1U) : 0U;
}

/**
 * @brief  将占空比百分比转换为 CCR 值
 *         CCR = ARR * duty_pct / 100
 */
static uint32_t duty_to_ccr(uint32_t arr, uint8_t duty_pct)
{
    if (duty_pct >= 100U) {
        return arr;
    }
    return (arr * (uint32_t)duty_pct) / 100U;
}

/* ────────────────── 公共 API 实现 ────────────────── */

void PWM_Init(PwmController_t *pwm, uint32_t freq_hz, uint8_t duty_pct)
{
    /* 参数边界检查 */
    if (freq_hz < WC_TX_FREQ_MIN_HZ) {
        freq_hz = WC_TX_FREQ_MIN_HZ;
    }
    if (freq_hz > WC_TX_FREQ_MAX_HZ) {
        freq_hz = WC_TX_FREQ_MAX_HZ;
    }
    if (duty_pct > 100U) {
        duty_pct = 100U;
    }

    pwm->freq_hz  = freq_hz;
    pwm->duty_pct = duty_pct;
    pwm->running  = false;

    /*
     * ── 平台相关初始化（STM32 HAL 伪代码） ──
     *
     * TIM_HandleTypeDef htim1 = {0};
     * htim1.Instance               = TIM1;
     * htim1.Init.Prescaler         = 0;
     * htim1.Init.CounterMode       = TIM_COUNTERMODE_UP;
     * htim1.Init.Period            = freq_to_arr(freq_hz);
     * htim1.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
     * htim1.Init.RepetitionCounter = 0;
     * HAL_TIM_PWM_Init(&htim1);
     *
     * TIM_OC_InitTypeDef sConfig = {0};
     * sConfig.OCMode       = TIM_OCMODE_PWM1;
     * sConfig.Pulse        = duty_to_ccr(htim1.Init.Period, duty_pct);
     * sConfig.OCPolarity   = TIM_OCPOLARITY_HIGH;
     * sConfig.OCNPolarity  = TIM_OCNPOLARITY_HIGH;
     * sConfig.OCFastMode   = TIM_OCFAST_DISABLE;
     * sConfig.OCIdleState  = TIM_OCIDLESTATE_RESET;
     * sConfig.OCNIdleState = TIM_OCNIDLESTATE_RESET;
     * HAL_TIM_PWM_ConfigChannel(&htim1, &sConfig, TIM_CHANNEL_1);
     *
     * TIM_BreakDeadTimeConfigTypeDef sBDT = {0};
     * sBDT.OffStateRunMode  = TIM_OSSR_DISABLE;
     * sBDT.OffStateIDLEMode = TIM_OSSI_DISABLE;
     * sBDT.LockLevel        = TIM_LOCKLEVEL_OFF;
     * sBDT.DeadTime         = 50;   // ~700 ns @ 72 MHz
     * sBDT.BreakState       = TIM_BREAK_DISABLE;
     * sBDT.AutomaticOutput  = TIM_AUTOMATICOUTPUT_ENABLE;
     * HAL_TIMEx_ConfigBreakDeadTime(&htim1, &sBDT);
     */

    PLATFORM_LOG("[PWM] 初始化完成: %lu Hz, 占空比 %u%%\r\n",
                 (unsigned long)freq_hz, (unsigned)duty_pct);
}

void PWM_Start(PwmController_t *pwm)
{
    if (pwm->running) {
        return;
    }
    /*
     * HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
     * HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1);
     */
    pwm->running = true;
    PLATFORM_LOG("[PWM] 启动: %lu Hz\r\n", (unsigned long)pwm->freq_hz);
}

void PWM_Stop(PwmController_t *pwm)
{
    if (!pwm->running) {
        return;
    }
    /*
     * HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_1);
     * HAL_TIMEx_PWMN_Stop(&htim1, TIM_CHANNEL_1);
     */
    pwm->running = false;
    PLATFORM_LOG("[PWM] 停止\r\n");
}

void PWM_SetFrequency(PwmController_t *pwm, uint32_t freq_hz)
{
    if (freq_hz < WC_TX_FREQ_MIN_HZ) {
        freq_hz = WC_TX_FREQ_MIN_HZ;
    }
    if (freq_hz > WC_TX_FREQ_MAX_HZ) {
        freq_hz = WC_TX_FREQ_MAX_HZ;
    }

    if (pwm->freq_hz == freq_hz) {
        return;
    }

    pwm->freq_hz = freq_hz;
    uint32_t arr = freq_to_arr(freq_hz);
    uint32_t ccr = duty_to_ccr(arr, pwm->duty_pct);

    /*
     * __HAL_TIM_SET_AUTORELOAD(&htim1, arr);
     * __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, ccr);
     */
    (void)arr;
    (void)ccr;

    PLATFORM_LOG("[PWM] 频率更新: %lu Hz\r\n", (unsigned long)freq_hz);
}

void PWM_SetDutyCycle(PwmController_t *pwm, uint8_t duty_pct)
{
    if (duty_pct > 100U) {
        duty_pct = 100U;
    }
    if (pwm->duty_pct == duty_pct) {
        return;
    }

    pwm->duty_pct = duty_pct;
    uint32_t arr = freq_to_arr(pwm->freq_hz);
    uint32_t ccr = duty_to_ccr(arr, duty_pct);

    /*
     * __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, ccr);
     */
    (void)arr;
    (void)ccr;

    PLATFORM_LOG("[PWM] 占空比更新: %u%%\r\n", (unsigned)duty_pct);
}

void PWM_SendPingBurst(PwmController_t *pwm, uint32_t duration_ms)
{
    PWM_Start(pwm);
    PLATFORM_DELAY_MS(duration_ms);
    PWM_Stop(pwm);
    PLATFORM_LOG("[PWM] Ping 脉冲完成 (%lu ms)\r\n", (unsigned long)duration_ms);
}

void PWM_StepFreqUp(PwmController_t *pwm)
{
    PWM_SetFrequency(pwm, pwm->freq_hz + WC_TX_FREQ_STEP_HZ);
}

void PWM_StepFreqDown(PwmController_t *pwm)
{
    if (pwm->freq_hz > WC_TX_FREQ_STEP_HZ + WC_TX_FREQ_MIN_HZ) {
        PWM_SetFrequency(pwm, pwm->freq_hz - WC_TX_FREQ_STEP_HZ);
    } else {
        PWM_SetFrequency(pwm, WC_TX_FREQ_MIN_HZ);
    }
}
