include ../common.mk
BUILD_DIR ?= build-$(LEVEL)-shake$(USE_SHAKE)
CFLAGS ?= -O3 -std=gnu11 -Wall -Wextra
CPPFLAGS += $(LAC_FLAGS)
SOURCES := $(LAC_SRC) op-ntt.c op_hash.c op_trng.c sm3.c sha256.c endian.c
OBJECTS := $(addprefix $(BUILD_DIR)/,$(notdir $(SOURCES:.c=.o)))
vpath %.c $(sort $(dir $(SOURCES)))
.PHONY: all check force
all: $(BUILD_DIR)/libpolarlac.a

$(BUILD_DIR)/libpolarlac.a: $(OBJECTS)
	$(AR) rcs $@ $^

$(BUILD_DIR)/config: force
	@mkdir -p $(@D)
	@echo '$(CC) $(CPPFLAGS) $(CFLAGS)' > $@.tmp
	@cmp -s $@.tmp $@ || mv $@.tmp $@
	@rm -f $@.tmp

$(BUILD_DIR)/%.o: %.c Makefile ../common.mk $(BUILD_DIR)/config
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

check:
	python3 ../../test/validate.py $(if $(ZIP),"$(ZIP)")

-include $(OBJECTS:.o=.d)
