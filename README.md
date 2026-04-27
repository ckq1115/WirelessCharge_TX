# WirelessCharge_TX — 无线充电发射端

基于 Qi 标准的无线充电发射端 (TX) 嵌入式软件，适配 STM32F103 系列微控制器。

## 功能特性

| 模块 | 说明 |
|------|------|
| **状态机** | IDLE → PING → IDENTIFICATION → CONFIGURATION → POWER_TRANSFER → FAULT |
| **PWM 控制** | TIM1 互补 PWM，频率 87.7 kHz – 205 kHz 可调，支持死区插入 |
| **ADC 采样** | Vbus 电压、线圈电流、内部温度三通道采样 |
| **通信** | Qi 反向散射调制解调，2 kbps，完整数据包收发状态机 |
| **保护** | OVP / OCP / OTP / FOD，带迟滞双阈值比较，故障回调通知 |

## 目录结构

```
WirelessCharge_TX/
├── Inc/
│   ├── wc_tx_config.h      # 全局可调参数
│   ├── main.h              # 平台抽象接口
│   ├── state_machine.h     # 状态机接口
│   ├── pwm_control.h       # PWM 控制接口
│   ├── adc_sensing.h       # ADC 采样接口
│   ├── communication.h     # 通信模块接口
│   └── protection.h        # 保护模块接口
├── Src/
│   ├── main.c              # 程序入口 & 平台抽象实现
│   ├── state_machine.c     # 状态机实现
│   ├── pwm_control.c       # PWM 控制实现
│   ├── adc_sensing.c       # ADC 采样实现
│   ├── communication.c     # 通信模块实现
│   └── protection.c        # 保护模块实现
├── Tests/
│   └── test_runner.c       # 单元测试
└── Makefile
```

## 构建方法

### 主机仿真构建（x86/x64）

```bash
make
./build/wc_tx
```

### ARM 交叉编译（STM32）

需要安装 `arm-none-eabi-gcc`：

```bash
make CROSS=1
# 生成 build/wc_tx.elf，使用 st-flash 或 J-Link 烧录
```

### 运行单元测试

```bash
make test
```

## 移植说明

1. **时钟**：在 `main.c` 中实现 `platform_get_tick_ms()` 和 `platform_delay_ms()`，通常映射到 `HAL_GetTick()` 和 `HAL_Delay()`。
2. **PWM**：在 `pwm_control.c` 中取消注释 STM32 HAL 代码，并补全定时器句柄。
3. **ADC**：在 `adc_sensing.c` 中替换平台相关采样代码，填入真实 ADC 原始值。
4. **通信**：将 `COMM_RxTick()` 注册到定时器捕获中断或 ADC DMA 完成中断。
5. **调试**：将 `platform_log()` 映射到 UART 发送函数。

## 保护阈值配置

所有阈值均在 `Inc/wc_tx_config.h` 中集中配置，无需修改源代码：

```c
#define OVP_THRESHOLD_MV   12500U   // 过压保护 12.5 V
#define OCP_THRESHOLD_MA    2000U   // 过流保护 2 A
#define OTP_THRESHOLD_C       85U   // 过温保护 85°C
```

## 状态机说明

```
IDLE ──(500ms)──► PING ──(检测到接收端)──► IDENTIFICATION
                    ▲                              │
                    │                     (收到ID包)▼
                    │                      CONFIGURATION
                    │                              │
                    │                    (协商完成) ▼
                    │                      POWER_TRANSFER
                    │                              │
                    └─────────(充电完成/超时)───────┘
                                                   │
                                       (任意故障)  ▼
                                                  FAULT
```
