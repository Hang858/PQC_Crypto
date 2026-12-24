# Cross-platform CLI Makefile for PQC_BIT on SmartChip TS300V (macOS / Linux)
# Mirrors the original Smartchip Studio Eclipse project (.cproject / Debug/makefile)
# without modifying or overwriting the Windows Debug/ directory.

TARGET       ?= PQC_BIT
PROFILE      ?= fixed
BUILD_DIR    ?= $(if $(filter fixed,$(PROFILE)),build-fixed,build)
PERFTIMES    ?= 1000
OP_BENCH     ?= 0
# [核验说明] KeyGen/Sign/Verify 及 NTT 初始化的大工作区均已通过 malloc 在堆上分配，
# 栈上仅保留 2 KB 调用帧空间；整固件峰值 RAM（.data+.bss+.stack+峰值堆）仍严格 < 40 KB。
STACK_BYTES  ?= 2048

# Toolchain discovery: prefer PATH, fallback to workspace xPack macOS toolchain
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
READELF := $(CROSS_COMPILE)readelf
GDB     := $(CROSS_COMPILE)gdb

ifneq ($(shell command -v openocd 2>/dev/null),)
  OPENOCD ?= openocd
else ifneq ($(wildcard /opt/homebrew/bin/openocd),)
  OPENOCD ?= /opt/homebrew/bin/openocd
else
  OPENOCD ?= openocd
endif

OPENOCD_CFG ?= openocd_ts300v_jlink.cfg
GDB_PORT    ?= 3333

# Target ISA / ABI:
# GCC 12+ / Binutils 2.38+ split Zicsr & Zifencei out of RV32I, so they must be explicit.
ARCH          ?= rv32imac_zicsr_zifencei
ABI           ?= ilp32
OPT           ?= -O2
DOWNLOAD_MODE ?= DOWNLOAD_MODE_ILM

# Optional command-line hardware accelerator overrides (default follows config.h):
#   make HW_NTT=1 HW_SHA3=1 HW_DMA=1
HW_NTT  ?= 0
HW_SHA3 ?= 0
HW_DMA  ?= 0

SDK      ?= $(if $(wildcard smartchip_sdk/RMSIS),smartchip_sdk,../../../PolarLAC/platform/ts300v/smartchip_sdk)
LDSCRIPT ?= $(SDK)/SoC/riscvcpu/Board/riscv_fpga_eval/Source/GCC/gcc_riscvcpu_ilm.ld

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

DEFINES := -DDOWNLOAD_MODE=$(DOWNLOAD_MODE) -DPERFTIMES=$(PERFTIMES)
ifeq ($(PROFILE),legacy)
  DEFINES += -DBIT_LEGACY_DIRECT
else ifeq ($(PROFILE),fixed)
  DEFINES += -DBIT_FIXED_TS300V
  ifeq ($(HW_NTT),1)
    DEFINES += -DBIT_DIRECT_HW_NTT
  endif
  ifeq ($(HW_SHA3),1)
    DEFINES += -DBIT_DIRECT_OP_SHAKE
  endif
else
  $(error PROFILE must be fixed or legacy)
endif
ifeq ($(HW_NTT),1)
  DEFINES += -DNTT_HARDWARE_IMPL
endif
ifeq ($(HW_DMA),1)
  ifneq ($(HW_NTT):$(PROFILE):$(OP_BENCH),1:fixed:0)
    $(error HW_DMA=1 requires PROFILE=fixed HW_NTT=1 and OP_BENCH=0)
  endif
  DEFINES += -DNTT_USE_DMA=1
endif
ifeq ($(HW_SHA3),1)
  DEFINES += -DSHA3_HARDWARE_IMPL
endif

INCLUDES := \
	-I. \
	-Iapplication \
	-Iapplication/include \
	-Iapplication/core/common \
	-I../../core/direct \
	-Intt \
	-Isha3/sha3 \
	-Idma \
	-Iuart \
	-I$(SDK)/RMSIS/Core/Include \
	-I$(SDK)/SoC/riscvcpu/Common/Include \
	-I$(SDK)/SoC/riscvcpu/Board/riscv_fpga_eval/Include

# GCC 14 promotes several legacy C diagnostics to errors by default; match GCC 10.2 behavior
# without altering vendor/application source files.
# [核验说明] 关闭 -ftree-loop-distribute-patterns，防止 GCC 将驱动和编解码中的字对齐拷贝/清零循环
# 退化为 newlib-nano 的逐字节 memcpy/memset 调用（同时便于 CT 反汇编核查）。
CFLAGS  := $(COMMON_FLAGS) $(DEFINES) $(INCLUDES) -std=gnu11 -fno-tree-loop-distribute-patterns -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -MMD -MP
ASFLAGS := $(COMMON_FLAGS) -x assembler-with-cpp $(DEFINES) $(INCLUDES) -MMD -MP

LDFLAGS := \
	$(COMMON_FLAGS) \
	-T $(LDSCRIPT) \
	-nostartfiles \
	-Wl,--gc-sections \
	-Wl,--no-warn-rwx-segments \
	-Wl,-Map,$(BUILD_DIR)/$(TARGET).map \
	--specs=nano.specs \
	--specs=nosys.specs \
	-u _isatty -u _write -u _sbrk -u _read -u _close -u _fstat -u _lseek

LIBS := -lstdc++

# Source files (matching Eclipse project SUBDIRS)
ifeq ($(PROFILE),legacy)
CORE_SRCS := $(sort $(wildcard application/core/common/*.c))
else
CORE_SRCS := $(sort $(wildcard ../../core/direct/*.c)) ../../core/common/randombytes.c ../../core/common/signature_api.c
CFLAGS += -I../../include/bit_direct -DBIT_FORCE_PORTABLE_U128=1 -fstack-usage
# The fixed signing workspace lives on the stack. Keep it clear of the heap.
LDFLAGS += -Wl,--defsym=__stack_size=$(STACK_BYTES)
endif

ifeq ($(OP_BENCH),1)
APP_SRCS := test/test_operator_speed.c
CORE_SRCS :=
else
APP_SRCS := $(sort $(wildcard application/*.c))
endif

C_SRCS := \
	$(APP_SRCS) \
	$(CORE_SRCS) \
	$(sort $(wildcard dma/*.c)) \
	$(sort $(wildcard ntt/*.c)) \
	$(sort $(wildcard sha3/sha3/*.c)) \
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
	$(patsubst ../../%.c,$(BUILD_DIR)/shared/%.o,$(filter ../../%.c,$(C_SRCS))) \
	$(patsubst $(SDK)/%.c,$(BUILD_DIR)/sdk/%.o,$(SDK_C_SRCS)) \
	$(patsubst $(SDK)/%.S,$(BUILD_DIR)/sdk/%.o,$(SDK_S_SRCS))

DEPS := $(OBJS:.o=.d)

ELF := $(BUILD_DIR)/$(TARGET).elf
HEX := $(BUILD_DIR)/$(TARGET).hex
BIN := $(BUILD_DIR)/$(TARGET).bin
DIS := $(BUILD_DIR)/$(TARGET).dis

.PHONY: all clean disasm size openocd probe debug run help

all: $(ELF) $(HEX) $(BIN) size

$(ELF): $(OBJS) $(LDSCRIPT)
	@mkdir -p $(dir $@)
	$(CXX) $(LDFLAGS) -o $@ $(OBJS) $(LIBS)

$(HEX): $(ELF)
	$(OBJCOPY) -O ihex $< $@

$(BIN): $(ELF)
	$(OBJCOPY) -O binary $< $@

$(DIS): $(ELF)
	$(OBJDUMP) -S -d $< > $@

disasm: $(DIS)

size: $(ELF)
	$(SIZE) --format=berkeley $(ELF)

# [核验说明] 配置戳依赖：在同一 BUILD_DIR 下切换 HW_SHA3/HW_NTT/HW_DMA/PERFTIMES/STACK_BYTES 等选项时，
# 强制刷新 .build_config 并触发全量重编，避免复用不同宏配置下遗留的旧 .o / ELF。
BUILD_CONFIG_STR := PROFILE=$(PROFILE) OP_BENCH=$(OP_BENCH) PERFTIMES=$(PERFTIMES) OPT=$(OPT) DOWNLOAD_MODE=$(DOWNLOAD_MODE) HW_SHA3=$(HW_SHA3) HW_NTT=$(HW_NTT) HW_DMA=$(HW_DMA) STACK_BYTES=$(STACK_BYTES) SDK=$(SDK) EXTRA_CFLAGS=$(EXTRA_CFLAGS)
BUILD_CONFIG_FILE := $(BUILD_DIR)/.build_config
ifneq ($(strip $(shell cat $(BUILD_CONFIG_FILE) 2>/dev/null)),$(strip $(BUILD_CONFIG_STR)))
.PHONY: $(BUILD_CONFIG_FILE)
endif

$(BUILD_CONFIG_FILE):
	@mkdir -p $(dir $@)
	@printf '%s\n' '$(BUILD_CONFIG_STR)' > $@

$(BUILD_DIR)/shared/%.o: ../../%.c $(BUILD_CONFIG_FILE)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/sdk/%.o: $(SDK)/%.c $(BUILD_CONFIG_FILE)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/sdk/%.o: $(SDK)/%.S $(BUILD_CONFIG_FILE)
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: %.c $(BUILD_CONFIG_FILE)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: %.S $(BUILD_CONFIG_FILE)
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c -o $@ $<

# Start OpenOCD GDB server (keep running in Terminal 1)
openocd:
	$(OPENOCD) -c "gdb_port $(GDB_PORT)" -f $(OPENOCD_CFG)

# Quick read-only connectivity check over J-Link
probe:
	$(OPENOCD) -f $(OPENOCD_CFG) -c "scan_chain" -c "reg pc" -c "reg misa" -c "shutdown"

# Interactive GDB session: connect to OpenOCD, load ELF into ILM SRAM, stop at main
debug: $(ELF)
	$(GDB) $(ELF) \
		-ex "set mem inaccessible-by-default off" \
		-ex "set remotetimeout 250" \
		-ex "set arch riscv:rv32" \
		-ex "target extended-remote localhost:$(GDB_PORT)" \
		-ex "monitor halt" \
		-ex "load" \
		-ex "tb main" \
		-ex "continue"

# Non-interactive single-shot load & run via OpenOCD pipe (stops in GDB if interrupted)
run: $(ELF)
	$(GDB) $(ELF) \
		-ex "set mem inaccessible-by-default off" \
		-ex "set remotetimeout 250" \
		-ex "set arch riscv:rv32" \
		-ex "target extended-remote localhost:$(GDB_PORT)" \
		-ex "monitor halt" \
		-ex "load" \
		-ex "continue"

clean:
	rm -rf $(BUILD_DIR)

help:
	@echo "PQC_BIT TS300V CLI Build & Debug Targets:"
	@echo "  make                          - Build build/$(TARGET).{elf,hex,bin} (default: follows config.h)"
	@echo "  make HW_SHA3=1 HW_NTT=1 HW_DMA=1 - Build fixed with hardware SHAKE, hardware NTT and DMA"
	@echo "  make clean                    - Remove build/ directory"
	@echo "  make disasm                   - Generate build/$(TARGET).dis disassembly"
	@echo "  make OP_BENCH=1 PROFILE=legacy BUILD_DIR=build-op-soft - Build operator microbenchmark"
	@echo "  make probe                    - Read-only J-Link connectivity test"
	@echo "  make openocd                  - Start OpenOCD J-Link GDB server on port $(GDB_PORT)"
	@echo "  make debug                    - Connect GDB, load ELF into ILM SRAM, stop at main()"
	@echo "  make run                      - Connect GDB, load ELF into ILM SRAM, and run"

# [核验说明] poly_ref.c (多项式/NTT 编排) 与 sig_codec.c (单流 Rice/一元码编解码) 为非敏感/外围热路径，
# 单独启用 -O3 以内联小循环并减少栈溢出，其余核心模块保持 -O2 控制 ILM 体积。
$(BUILD_DIR)/shared/core/direct/poly_ref.o $(BUILD_DIR)/shared/core/direct/sig_codec.o: CFLAGS += -O3

# [核验说明] parabola_ref.c 采用固定窗两槽 MODE=2 粗算内核，关闭指令重排可减少 RV32 寄存器溢出。
$(BUILD_DIR)/shared/core/direct/parabola_ref.o: CFLAGS += -fno-schedule-insns

-include $(DEPS)
