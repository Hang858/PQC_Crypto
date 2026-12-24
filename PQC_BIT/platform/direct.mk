# Portable BiT-fixed std/128 core shared by the two host-side platforms.
DIRECT_CORE := ../../core/direct
DIRECT_MODULES := bounds fips202 key_pack ntt_7681 parabola_ref parabola_response poly_common poly_ref sig_codec sign_api sign_core spectral symmetric verify_core
DIRECT_OBJECTS := $(addprefix $(BUILD)/direct/,$(addsuffix .o,$(DIRECT_MODULES)))
DIRECT_GLUE := $(addprefix $(BUILD)/,$(addsuffix .o,randombytes signature_api op_trng))
DIRECT_TEST_RANDOM := $(addprefix $(BUILD)/,$(addsuffix .o,kat_drng kat_random op_hash sha256 sm3 endian))
DIRECT_FLAGS := -I../../include -I../../include/bit_direct -I. -Isoft
DIRECT_TESTFLAGS := $(DIRECT_FLAGS) -Itest -Itest/reference
DIRECT_BENCH_ARGS ?=
DIRECT_CONFIG := $(BUILD)/direct/.config
DIRECT_CONFIG_VALUE := CC=$(CC)|AR=$(AR)|CPPFLAGS=$(CPPFLAGS)|CFLAGS=$(CFLAGS)|LDLIBS=$(LDLIBS)

.DEFAULT_GOAL := all
.PHONY: all check benchmark benchmark-kat kat clean sanitize stack FORCE
all: $(BUILD)/libpqc_bit.a

$(BUILD)/direct:
	mkdir -p $@

# Record the effective flags so changing optimization levels rebuilds objects.
$(DIRECT_CONFIG): FORCE | $(BUILD)/direct
	@printf '%s\n' '$(subst ','\'',$(DIRECT_CONFIG_VALUE))' > $@.tmp
	@if cmp -s $@.tmp $@; then $(RM) $@.tmp; else mv $@.tmp $@; fi

$(BUILD)/direct/%.o: $(DIRECT_CORE)/%.c $(DIRECT_CONFIG) | $(BUILD)/direct
	$(CC) $(CPPFLAGS) $(DIRECT_FLAGS) $(CFLAGS) -MMD -MP -fstack-usage -c $< -o $@

$(BUILD)/%.o: ../../core/common/%.c $(DIRECT_CONFIG) | $(BUILD)/direct
	$(CC) $(CPPFLAGS) $(DIRECT_FLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/%.o: soft/%.c $(DIRECT_CONFIG) | $(BUILD)/direct
	$(CC) $(CPPFLAGS) $(DIRECT_FLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/libpqc_bit.a: $(DIRECT_OBJECTS) $(DIRECT_GLUE)
	$(RM) $@
	$(AR) rcs $@ $^

$(BUILD)/kat_drng.o: test/reference/drng.c $(DIRECT_CONFIG) | $(BUILD)/direct
	$(CC) $(CPPFLAGS) $(DIRECT_TESTFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/kat_random.o: test/reference/op_trng_kat.c $(DIRECT_CONFIG) | $(BUILD)/direct
	$(CC) $(CPPFLAGS) $(DIRECT_TESTFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/benchmark: test/benchmark.c $(BUILD)/libpqc_bit.a
	$(CC) $(CPPFLAGS) $(DIRECT_TESTFLAGS) $(CFLAGS) -DBIT_BENCH_PRODUCTION=1 $^ $(LDLIBS) -o $@

$(BUILD)/benchmark-kat: test/benchmark.c $(DIRECT_TEST_RANDOM) $(BUILD)/libpqc_bit.a
	$(CC) $(CPPFLAGS) $(DIRECT_TESTFLAGS) $(CFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/KAT_SIG: test/KAT_SIG.c $(DIRECT_TEST_RANDOM) $(BUILD)/libpqc_bit.a
	$(CC) $(CPPFLAGS) $(DIRECT_TESTFLAGS) $(CFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/test_direct_api: ../pc/test/test_direct_api.c $(BUILD)/libpqc_bit.a ../pc/test/api_input_checks.h
	$(CC) $(CPPFLAGS) $(DIRECT_TESTFLAGS) $(CFLAGS) $< $(BUILD)/libpqc_bit.a $(LDLIBS) -o $@

check: $(BUILD)/test_direct_api $(BUILD)/benchmark-kat
	cd $(BUILD) && ./test_direct_api && ./benchmark-kat

benchmark: $(BUILD)/benchmark
	cd $(BUILD) && ./benchmark $(DIRECT_BENCH_ARGS)

benchmark-kat: $(BUILD)/benchmark-kat
	cd $(BUILD) && ./benchmark-kat $(DIRECT_BENCH_ARGS)

kat: $(BUILD)/KAT_SIG
	cd $(BUILD) && ./KAT_SIG

stack: all
	cat $(BUILD)/direct/*.su

sanitize:
	$(MAKE) BUILD=build-fixed-asan CFLAGS='-O1 -g -std=c11 -Wall -Wextra -Wpedantic -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer' check

clean:
	$(RM) -r $(BUILD)

-include $(DIRECT_OBJECTS:.o=.d) $(DIRECT_GLUE:.o=.d) $(DIRECT_TEST_RANDOM:.o=.d)

FORCE:
