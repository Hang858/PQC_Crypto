CC = gcc
AR = ar

PROJECT_PATH = ../..
INCLUDE_PATH = $(PROJECT_PATH)/include
CORE_PATH = $(PROJECT_PATH)/core
COMMON_PATH = $(CORE_PATH)/common
TEST_PATH = test

CFLAGS = -O3 -Wall -Wextra -Wpedantic -std=c99 -DUSE_HARDWARE_HASH \
	-I$(INCLUDE_PATH) -I$(CORE_PATH) -I$(COMMON_PATH) \
	-I$(TEST_PATH) -I. -Isoft

COMMON_SRCS = encode kem matrix pack pke sample scloudplus_params fips202 random util
PLATFORM_SRCS = op_hash op_matrix op_trng op_fpr sha256 sm3 endian
LIB = libpqc_scloudplus.a
TEST_EXE = test_scloudplus_ref
KAT_EXE = verify_kat_scloudplus

all: $(LIB)

$(LIB): $(COMMON_SRCS:%=%.o) $(PLATFORM_SRCS:%=%.o)
	$(AR) -r $@ $^

%.o: $(COMMON_PATH)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: soft/%.c
	$(CC) $(CFLAGS) -c $< -o $@

tests_main.o: $(TEST_PATH)/tests_main.c
	$(CC) $(CFLAGS) -c $< -o $@

verify_kat.o: $(TEST_PATH)/verify_kat.c
	$(CC) $(CFLAGS) -c $< -o $@

drng.o: $(TEST_PATH)/drng.c
	$(CC) $(CFLAGS) -c $< -o $@

$(TEST_EXE): $(LIB) tests_main.o
	$(CC) $(CFLAGS) -o $@ tests_main.o $(LIB)

$(KAT_EXE): $(COMMON_SRCS:%=%.o) op_hash.o op_matrix.o op_fpr.o sha256.o sm3.o endian.o verify_kat.o drng.o
	$(CC) $(CFLAGS) -o $@ $^

test: $(TEST_EXE)
	./$(TEST_EXE)

clean:
	rm -f *.o *.a $(TEST_EXE) $(KAT_EXE)
