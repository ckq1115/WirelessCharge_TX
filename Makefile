# ==============================================================
# 无线充电发射端 (WirelessCharge TX) Makefile
# ==============================================================
# 支持原生主机构建（用于单元测试/仿真）和 ARM 交叉编译。
#
# 用法:
#   make              # 主机 x86/x64 构建（调试/仿真）
#   make CROSS=1      # ARM Cortex-M3 交叉编译
#   make test         # 编译并运行单元测试
#   make clean        # 清理构建产物
# ==============================================================

TARGET  := wc_tx

INC_DIR := Inc
SRC_DIR := Src
BUILD_DIR := build

SRCS := $(wildcard $(SRC_DIR)/*.c)
OBJS := $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/%.o, $(SRCS))

# ── 编译器选择 ──────────────────────────────────────────────
ifdef CROSS
CC      := arm-none-eabi-gcc
CFLAGS  := -mcpu=cortex-m3 -mthumb -O2 -Wall -Wextra \
           -ffunction-sections -fdata-sections \
           -I$(INC_DIR) -DSTM32F103xB
LDFLAGS := -Wl,--gc-sections -specs=nosys.specs -lm
EXT     := .elf
else
CC      := gcc
CFLAGS  := -O0 -g -Wall -Wextra -I$(INC_DIR) -DSIMULATION
LDFLAGS := -lm
EXT     :=
endif

# ── 构建规则 ────────────────────────────────────────────────
.PHONY: all clean test

all: $(BUILD_DIR)/$(TARGET)$(EXT)

$(BUILD_DIR)/$(TARGET)$(EXT): $(OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)
	@echo ">>> 构建完成: $@"

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR)

# ── 单元测试 ────────────────────────────────────────────────
TEST_DIR  := Tests
TEST_SRCS := $(wildcard $(TEST_DIR)/*.c)

test: $(BUILD_DIR)/test_runner
	$(BUILD_DIR)/test_runner

$(BUILD_DIR)/test_runner: $(TEST_SRCS) \
    $(BUILD_DIR)/communication.o \
    $(BUILD_DIR)/protection.o \
    $(BUILD_DIR)/pwm_control.o \
    $(BUILD_DIR)/state_machine.o \
    $(BUILD_DIR)/adc_sensing.o
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)
