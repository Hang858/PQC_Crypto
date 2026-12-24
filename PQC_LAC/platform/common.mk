LEVEL ?= 128
USE_SHAKE ?= 0
ifeq ($(filter $(LEVEL),Light 128 256 512),)
$(error LEVEL must be Light, 128, 256 or 512)
endif
ifeq ($(filter $(USE_SHAKE),0 1),)
$(error USE_SHAKE must be 0 or 1)
endif
CORE := ../../core
LEVEL_DIR := $(CORE)/$(LEVEL)
POLAR_DIR := $(if $(filter Light 128,$(LEVEL)),$(CORE)/small,$(LEVEL_DIR))
LAC_FLAGS := -I../../include -I$(LEVEL_DIR) -I$(POLAR_DIR) -I$(CORE) -DBIT_USE_SHAKE=$(USE_SHAKE)
LAC_SRC := $(CORE)/kem.c $(CORE)/ntt.c $(CORE)/symmetric.c $(POLAR_DIR)/polar.c \
           $(LEVEL_DIR)/pke.c $(LEVEL_DIR)/sample.c $(LEVEL_DIR)/poly.c
