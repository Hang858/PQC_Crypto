include ../common.mk
HW_NTT ?= 1
HW_SHA3 ?= $(USE_SHAKE)
USE_DMA ?= $(HW_NTT)
NTESTS ?= 10
STACK_BYTES ?= 65536
OPT ?= -O2
ZIP ?= ../../../ngcc_lac.zip
SDK ?= ../../../PolarLAC/platform/ts300v/smartchip_sdk
ifeq ($(filter $(HW_NTT)$(USE_DMA),00 10 11),)
$(error USE_DMA=1 requires HW_NTT=1)
endif
ifeq ($(filter $(USE_SHAKE)$(HW_SHA3),00 10 11),)
$(error HW_SHA3=1 requires USE_SHAKE=1)
endif

BUILD_DIR ?= build-$(LEVEL)-shake$(USE_SHAKE)-hw$(HW_NTT)$(HW_SHA3)-dma$(USE_DMA)
TARGET := $(BUILD_DIR)/PQC_LAC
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
OBJCOPY := $(CROSS_COMPILE)objcopy
SIZE    := $(CROSS_COMPILE)size

ARCH          ?= rv32imac_zicsr_zifencei
SOC := $(SDK)/SoC/riscvcpu
BOARD := $(SOC)/Board/riscv_fpga_eval
COMMON := $(SOC)/Common/Source
LD_SCRIPT ?= gcc_riscvcpu_ilm.ld
FLAGS := -march=$(ARCH) -mabi=ilp32 -mcmodel=medany -mno-save-restore $(OPT) -g \
         -ffunction-sections -fdata-sections -fno-tree-loop-distribute-patterns -fno-strict-aliasing
CPPFLAGS := $(LAC_FLAGS) -I../../test -I$(BUILD_DIR) -Intt -Isha3 -Idma -Imem \
            -I$(SDK)/RMSIS/Core/Include -I$(SOC)/Common/Include -I$(BOARD)/Include \
            -DDOWNLOAD_MODE=DOWNLOAD_MODE_ILM -DNTESTS=$(NTESTS)
SRC := $(LAC_SRC) test_lac.c ../../test/entropy.c ../../test/drng.c mem/memops.c \
       $(wildcard $(COMMON)/*.c $(COMMON)/Drivers/*.c $(COMMON)/Stubs/*.c)
ifeq ($(HW_NTT),1)
CPPFLAGS += -DLAC_HW_NTT
SRC += ntt/lac_ntt.c ntt/ntt_ll_drv.c
ifeq ($(USE_DMA),1)
CPPFLAGS += -DLAC_USE_DMA
SRC += dma/dw_ahb_dmac.c
endif
else
SRC += ../pc/op-ntt.c
endif
ifeq ($(HW_SHA3),1)
SRC += sha3/sha3.c sha3/lac_hash.c
else
SRC += ../pc/op_hash.c ../pc/sha256.c ../pc/sm3.c ../pc/endian.c
endif
ASM := $(wildcard $(COMMON)/GCC/*.S)
OBJ := $(addprefix $(BUILD_DIR)/,$(notdir $(SRC:.c=.o) $(ASM:.S=.o)))
vpath %.c $(sort $(dir $(SRC)))
vpath %.S $(COMMON)/GCC
.PHONY: all force
all: $(TARGET).bin
	$(SIZE) $(TARGET).elf

$(BUILD_DIR)/config: force
	@mkdir -p $(@D)
	@echo '$(CC) $(FLAGS) $(CPPFLAGS) $(STACK_BYTES) $(ZIP) $(SDK)' > $@.tmp
	@cmp -s $@.tmp $@ || mv $@.tmp $@
	@rm -f $@.tmp

$(BUILD_DIR)/vector.h: $(ZIP) ../../test/firmware_vector.py ../../test/validate.py $(BUILD_DIR)/config
	@python3 ../../test/firmware_vector.py "$(ZIP)" $(LEVEL) $(USE_SHAKE) > $@.tmp && mv $@.tmp $@

$(BUILD_DIR)/test_lac.o: $(BUILD_DIR)/vector.h
$(BUILD_DIR)/%.o: %.c $(BUILD_DIR)/config Makefile ../common.mk
	$(CC) $(FLAGS) $(CPPFLAGS) -std=gnu11 -fstack-usage -MMD -MP -c $< -o $@
$(BUILD_DIR)/%.o: %.S $(BUILD_DIR)/config Makefile
	$(CC) $(FLAGS) $(CPPFLAGS) -MMD -MP -c $< -o $@
$(TARGET).elf: $(OBJ) $(LD_SCRIPT)
	$(CC) $(FLAGS) -nostartfiles --specs=nano.specs --specs=nosys.specs \
	    -Wl,--gc-sections,--no-warn-rwx-segments,--defsym=__stack_size=$(STACK_BYTES),-Map,$(TARGET).map \
	    -T $(LD_SCRIPT) $(OBJ) -o $@
$(TARGET).bin: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@
-include $(OBJ:.o=.d)
