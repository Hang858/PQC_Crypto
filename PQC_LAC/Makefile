ZIP ?= $(abspath ../ngcc_lac.zip)
.PHONY: all pc check legacy model firmware matrix
all: pc
pc:
	$(MAKE) -C platform/pc
check:
	python3 test/validate.py "$(ZIP)"
legacy:
	python3 test/legacy.py
model:
	python3 test/model.py "$(ZIP)"
firmware:
	$(MAKE) -C platform/ts300v ZIP="$(ZIP)"
matrix:
	@set -e; for level in Light 128 256 512; do \
	  for shake in 0 1; do \
	    $(MAKE) -C platform/pc LEVEL=$$level USE_SHAKE=$$shake; \
	    for flags in "USE_DMA=1" "USE_DMA=0" "HW_NTT=0 HW_SHA3=0"; do \
	      $(MAKE) -C platform/ts300v ZIP="$(ZIP)" LEVEL=$$level USE_SHAKE=$$shake $$flags; \
	    done; \
	  done; \
	done
