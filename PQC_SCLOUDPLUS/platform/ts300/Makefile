# Cross-platform CLI Makefile for PQC_SCLOUDPLUS on SmartChip TS300V (macOS / Linux)
#
# Examples:
#   make                                  # Default benchmark build (128/192/256, HW SHA3 + HW MAT)
#   make USE_UART=1                       # UART test firmware (all 3 levels)
#   make EXTRA_DEFINES="-DDISABLE_MAT_HARDWARE_IMPL"

TARGET        ?= PQC_SCLOUDPLUS
BUILD_DIR     ?= build-ts300
STACK_BYTES   ?= 2048
USE_UART      ?= 0

LOCAL_TOOLCHAIN_BIN := $(abspath ../../../toolchain-macos/xpack-riscv-none-elf-gcc-14.2.0-3/bin)
EXP_TOOLCHAIN_BIN   := $(abspath ../../../../exp/toolchain-macos/xpack-riscv-none-elf-gcc-14.2.0-3/bin)
ifneq ($(shell command -v riscv-none-elf-gcc 2>/dev/null),)
  CROSS_COMPILE ?= riscv-none-elf-
else ifneq ($(wildcard $(LOCAL_TOOLCHAIN_BIN)/riscv-none-elf-gcc),)
  CROSS_COMPILE ?= $(LOCAL_TOOLCHAIN_BIN)/riscv-none-elf-
else ifneq ($(wildcard $(EXP_TOOLCHAIN_BIN)/riscv-none-elf-gcc),)
  CROSS_COMPILE ?= $(EXP_TOOLCHAIN_BIN)/riscv-none-elf-
else
  CROSS_COMPILE ?= riscv-none-elf-
endif

CC      := $(CROSS_COMPILE)gcc
CXX     := $(CROSS_COMPILE)g++
OBJCOPY := $(CROSS_COMPILE)objcopy
OBJDUMP := $(CROSS_COMPILE)objdump
SIZE    := $(CROSS_COMPILE)size

ARCH          ?= rv32imac_zicsr_zifencei
ABI           ?= ilp32
OPT           ?= -O2
DOWNLOAD_MODE ?= DOWNLOAD_MODE_ILM
SDK           ?= $(if $(wildcard smartchip_sdk/RMSIS),smartchip_sdk,../../../PolarLAC/platform/ts300v/smartchip_sdk)
LDSCRIPT      ?= $(SDK)/SoC/riscvcpu/Board/riscv_fpga_eval/Source/GCC/gcc_riscvcpu_ilm.ld

COMMON_FLAGS := \
	-march=$(ARCH) \
	-mabi=$(ABI) \
	-mcmodel=medany \
	-mno-save-restore \
	$(OPT) \
	-falign-loops=4 \
	-falign-functions=4 \
	-ffunction-sections \
	-fdata-sections \
	-fno-common \
	-g

DEFINES := -DDOWNLOAD_MODE=$(DOWNLOAD_MODE) -DUSE_HARDWARE_HASH -DSCLOUDPLUS_USE_CUSTOM_HEAP=1
ifeq ($(USE_UART),1)
  DEFINES += -DUSE_UART_MAIN=1
else
  DEFINES += -DUSE_UART_MAIN=0
endif
ifdef EXTRA_DEFINES
  DEFINES += $(EXTRA_DEFINES)
endif

INCLUDES := \
	-I. \
	-I../../include \
	-I../../core/common \
	-Imat \
	-Isha3 \
	-Isoft \
	-Iuart \
	-I$(SDK)/RMSIS/Core/Include \
	-I$(SDK)/SoC/riscvcpu/Common/Include \
	-I$(SDK)/SoC/riscvcpu/Board/riscv_fpga_eval/Include

CFLAGS  := $(COMMON_FLAGS) $(DEFINES) $(INCLUDES) -std=gnu11 -fno-tree-loop-distribute-patterns -fstack-usage -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -MMD -MP
ASFLAGS := $(COMMON_FLAGS) -x assembler-with-cpp $(DEFINES) $(INCLUDES) -MMD -MP

LDFLAGS := \
	$(COMMON_FLAGS) \
	-T $(LDSCRIPT) \
	-nostartfiles \
	-Wl,--gc-sections \
	-Wl,--no-warn-rwx-segments \
	-Wl,--defsym=__stack_size=$(STACK_BYTES) \
	-Wl,-Map,$(BUILD_DIR)/$(TARGET).map \
	--specs=nano.specs \
	--specs=nosys.specs \
	-u _isatty -u _write -u _sbrk -u _read -u _close -u _fstat -u _lseek

LIBS := -lstdc++

CORE_SRCS := $(sort $(wildcard ../../core/common/*.c))

C_SRCS := \
	$(CORE_SRCS) \
	$(sort $(wildcard mat/*.c)) \
	$(sort $(wildcard sha3/*.c)) \
	$(sort $(wildcard soft/*.c)) \
	$(sort $(wildcard test/*.c)) \
	$(sort $(wildcard uart/*.c))

SDK_C_SRCS := \
	$(sort $(wildcard $(SDK)/SoC/riscvcpu/Common/Source/*.c)) \
	$(sort $(wildcard $(SDK)/SoC/riscvcpu/Common/Source/Drivers/*.c)) \
	$(sort $(wildcard $(SDK)/SoC/riscvcpu/Common/Source/Stubs/*.c)) \
	$(sort $(wildcard $(SDK)/SoC/riscvcpu/Board/riscv_fpga_eval/Source/*.c))

SDK_S_SRCS := \
	$(SDK)/SoC/riscvcpu/Common/Source/GCC/intexc_riscvcpu.S \
	$(SDK)/SoC/riscvcpu/Common/Source/GCC/startup_riscvcpu.S

OBJS := \
	$(patsubst ../../%.c,$(BUILD_DIR)/shared/%.o,$(filter ../../%.c,$(C_SRCS))) \
	$(patsubst %.c,$(BUILD_DIR)/%.o,$(filter-out ../../%.c,$(C_SRCS))) \
	$(patsubst $(SDK)/%.c,$(BUILD_DIR)/sdk/%.o,$(SDK_C_SRCS)) \
	$(patsubst $(SDK)/%.S,$(BUILD_DIR)/sdk/%.o,$(SDK_S_SRCS))

DEPS := $(OBJS:.o=.d)

ELF := $(BUILD_DIR)/$(TARGET).elf
BIN := $(BUILD_DIR)/$(TARGET).bin
HEX := $(BUILD_DIR)/$(TARGET).hex

.PHONY: all clean

all: $(ELF) $(BIN) $(HEX)
	@$(SIZE) $(ELF)

$(ELF): $(OBJS) $(LDSCRIPT)
	@mkdir -p $(dir $@)
	$(CXX) $(LDFLAGS) -o $@ $(OBJS) $(LIBS)

$(BIN): $(ELF)
	$(OBJCOPY) -O binary $< $@

$(HEX): $(ELF)
	$(OBJCOPY) -O ihex $< $@

$(BUILD_DIR)/shared/%.o: ../../%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/sdk/%.o: $(SDK)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/sdk/%.o: $(SDK)/%.S
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c -o $@ $<

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
