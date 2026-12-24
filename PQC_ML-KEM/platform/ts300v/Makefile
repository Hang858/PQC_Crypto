# Cross-platform CLI Makefile for PQC_ML-KEM on SmartChip TS300V (macOS / Linux)
#
# Examples:
#   make                                  # ML-KEM-512, 100 rounds, DMA enabled, -O2
#   make LEVEL=768 NTESTS=1000            # ML-KEM-768, 1000 rounds, DMA enabled
#   make LEVEL=1024 USE_DMA=0             # ML-KEM-1024, 4-word unrolled PIO
#   make USE_UART=1                       # UART test firmware (all 3 levels)

LEVEL         ?= 512
NTESTS        ?= 100
USE_DMA       ?= 1
USE_UART      ?= 0
STACK_BYTES   ?= 2048

TARGET        ?= $(if $(filter 1,$(USE_UART)),MLKEM_UART,MLKEM$(LEVEL))
BUILD_DIR     ?= $(if $(filter 1,$(USE_UART)),build-opt-uart,build-opt-kem$(LEVEL))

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

DEFINES := \
	-DDOWNLOAD_MODE=$(DOWNLOAD_MODE) \
	-DUSE_UART_MAIN=$(USE_UART) \
	-DSEC_LEVEL=MLKEM_$(LEVEL) \
	-DNTESTS=$(NTESTS)

ifeq ($(USE_DMA),1)
  DEFINES += -DNTT_USE_DMA=1
endif
ifdef EXTRA_DEFINES
  DEFINES += $(EXTRA_DEFINES)
endif

INCLUDES := \
	-I. \
	-I../../include \
	-I../../core \
	-I../../core/mlkem_512 \
	-I../../core/mlkem_768 \
	-I../../core/mlkem_1024 \
	-Idma \
	-Imem \
	-Intt \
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

CORE_SRCS := \
	$(sort $(wildcard ../../core/*.c)) \
	$(sort $(wildcard ../../core/mlkem_512/*.c)) \
	$(sort $(wildcard ../../core/mlkem_768/*.c)) \
	$(sort $(wildcard ../../core/mlkem_1024/*.c))

DMA_SRCS := $(if $(filter 1,$(USE_DMA)),$(sort $(wildcard dma/*.c)),)

C_SRCS := \
	test_kyber.c \
	$(CORE_SRCS) \
	$(DMA_SRCS) \
	$(sort $(wildcard mem/*.c)) \
	$(sort $(wildcard ntt/*.c)) \
	$(sort $(wildcard sha3/*.c)) \
	$(sort $(wildcard soft/*.c)) \
	$(sort $(wildcard uart/*.c))

SDK_C_SRCS := \
	$(sort $(wildcard $(SDK)/SoC/riscvcpu/Common/Source/*.c)) \
	$(sort $(wildcard $(SDK)/SoC/riscvcpu/Common/Source/Drivers/*.c)) \
	$(sort $(wildcard $(SDK)/SoC/riscvcpu/Common/Source/Stubs/*.c))

SDK_S_SRCS := \
	$(sort $(wildcard $(SDK)/SoC/riscvcpu/Common/Source/GCC/*.S))

OBJS := \
	$(patsubst %.c,$(BUILD_DIR)/%.o,$(filter-out ../../%.c,$(C_SRCS))) \
	$(patsubst ../../%.c,$(BUILD_DIR)/core_shared/%.o,$(filter ../../%.c,$(C_SRCS))) \
	$(patsubst $(SDK)/%.c,$(BUILD_DIR)/sdk/%.o,$(SDK_C_SRCS)) \
	$(patsubst $(SDK)/%.S,$(BUILD_DIR)/sdk/%.o,$(SDK_S_SRCS))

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
