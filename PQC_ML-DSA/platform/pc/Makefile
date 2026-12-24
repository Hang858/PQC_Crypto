# This Makefile can be used with GNU Make or BSD Make
CC = gcc
# 定义删除命令，兼容 Windows 和 Unix
# 从环境变量中读取 COMSPEC（Windows 特有环境变量）
# 使用 $(shell) 函数从环境中读取
COMSPEC_ENV := $(shell echo $$COMSPEC)
ifneq ($(COMSPEC_ENV),)
    RM = del /Q /F
else
    RM = rm -f
endif

LIB=libml-dsa-44_clean.a
# 头文件路径（根目录和 soft 目录）
ROOT_HEADERS=mldsa.h fips202.h ntt.h packing.h params.h poly.h polyvec.h reduce.h rounding.h sign.h symmetric.h operator_interface.h op_sha256.h op_sm3.h
SOFT_HEADERS=soft/sha256.h soft/sm3.h
HEADERS=$(ROOT_HEADERS) $(SOFT_HEADERS)
# 目标文件（根目录和 soft 目录）
ROOT_OBJECTS=fips202.o ntt.o packing.o poly.o polyvec.o reduce.o rounding.o sign.o symmetric-shake.o
SOFT_OBJECTS=soft/op_ntt.o soft/op_hash.o soft/op_trng.o soft/sha256.o soft/sm3.o
OBJECTS=$(ROOT_OBJECTS) $(SOFT_OBJECTS) 

# 包含当前目录和 soft 目录的头文件路径
CFLAGS=-O3 -Wall -Wextra -Wpedantic -Werror -Wredundant-decls -std=c99 -I. -Isoft $(EXTRAFLAGS)

# 测试程序路径
TEST_SRC=test/test_dilithium.c
TEST_EXE=test_dilithium

all: $(LIB)

# 根目录中的 .c 文件编译规则
%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c -o $@ $<

# soft 目录中的 .c 文件编译规则
soft/%.o: soft/%.c $(HEADERS)
	$(CC) $(CFLAGS) -c -o $@ $<

$(LIB): $(OBJECTS)
	$(AR) -r $@ $(OBJECTS)

# 编译测试程序
$(TEST_EXE): $(LIB) $(TEST_SRC)
	$(CC) $(TEST_CFLAGS) -I. $(TEST_SRC) -o $@ -L. -lml-dsa-44_clean

# 运行测试
test: $(TEST_EXE)
	./$(TEST_EXE)

clean:
ifneq ($(COMSPEC_ENV),)
	-$(RM) fips202.o ntt.o packing.o poly.o polyvec.o reduce.o rounding.o sign.o symmetric-shake.o 2>nul
	-$(RM) soft\op_ntt.o soft\op_hash.o soft\op_trng.o soft\sha256.o soft\sm3.o 2>nul
else
	-$(RM) $(ROOT_OBJECTS) 2>nul
	-$(RM) $(SOFT_OBJECTS) 2>nul
endif
	-$(RM) $(LIB) 2>nul
	-$(RM) $(TEST_EXE).exe 2>nul
	-$(RM) $(TEST_EXE) 2>nul

# 清理测试程序
clean-test:
	-$(RM) $(TEST_EXE).exe 2>nul
	-$(RM) $(TEST_EXE) 2>nul
