# Cross-platform CLI Makefile for PQC_FRODOKEM on SmartChip TS300V (macOS / Linux)
#
# Examples:
#   make                                  # Default build (follows my_config.h)
#   make BUILD_DIR=build-hwmat EXTRA_DEFINES="-DMAT_HARDWARE_IMPL"
#   make USE_UART=1

TARGET        ?= PQC_FRODOKEM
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
LDSCRIPT      ?= smartchip_sdk/SoC/riscvcpu/Board/riscv_fpga_eval/Source/GCC/gcc_riscvcpu_ilm.ld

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

DEFINES := -DDOWNLOAD_MODE=$(DOWNLOAD_MODE)
ifeq ($(USE_UART),1)
  DEFINES += -DUSE_UART_MAIN=1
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
	-Ismartchip_sdk/RMSIS/Core/Include \
	-Ismartchip_sdk/SoC/riscvcpu/Common/Include \
	-Ismartchip_sdk/SoC/riscvcpu/Board/riscv_fpga_eval/Include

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

CORE_SRCS := $(filter-out ../../core/common/frodo_macrify_reference.c,$(sort $(wildcard ../../core/common/*.c)))

C_SRCS := \
	$(CORE_SRCS) \
	$(sort $(wildcard mat/*.c)) \
	$(sort $(wildcard sha3/*.c)) \
	$(sort $(wildcard soft/*.c)) \
	$(sort $(wildcard test/*.c)) \
	$(sort $(wildcard uart/*.c)) \
	$(sort $(wildcard smartchip_sdk/SoC/riscvcpu/Common/Source/*.c)) \
	$(sort $(wildcard smartchip_sdk/SoC/riscvcpu/Common/Source/Drivers/*.c)) \
	$(sort $(wildcard smartchip_sdk/SoC/riscvcpu/Common/Source/Stubs/*.c))

S_SRCS := $(sort $(wildcard smartchip_sdk/SoC/riscvcpu/Common/Source/GCC/*.S))

OBJS := \
	$(patsubst %.c,$(BUILD_DIR)/%.o,$(filter-out ../../%.c,$(C_SRCS))) \
	$(patsubst ../../%.c,$(BUILD_DIR)/core_shared/%.o,$(filter ../../%.c,$(C_SRCS))) \
	$(patsubst %.S,$(BUILD_DIR)/%.o,$(S_SRCS))

DEPS := $(OBJS:.o=.d)

ELF := $(BUILD_DIR)/$(TARGET).elf
BIN := $(BUILD_DIR)/$(TARGET).bin
DIS := $(BUILD_DIR)/$(TARGET).dis

.PHONY: all clean disasm size

all: $(ELF) $(BIN) size

$(ELF): $(OBJS) $(LDSCRIPT)
	@mkdir -p $(dir $@)
	$(CXX) $(LDFLAGS) -o $@ $(OBJS) $(LIBS)

$(BIN): $(ELF)
	$(OBJCOPY) -O binary $< $@

$(DIS): $(ELF)
	$(OBJDUMP) -S -d $< > $@

disasm: $(DIS)

size: $(ELF)
	$(SIZE) --format=berkeley $(ELF)

$(BUILD_DIR)/core_shared/%.o: ../../%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
