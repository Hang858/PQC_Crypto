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
LIB=libml-kem-512_clean.a
# 头文件路径（根目录和 soft 目录）
ROOT_HEADERS=api.h cbd.h indcpa.h kem.h ntt.h params.h poly.h polyvec.h reduce.h symmetric.h verify.h fips202.h operator_interface.h op_sha256.h op_sm3.h
SOFT_HEADERS=soft/sha256.h soft/sm3.h
HEADERS=$(ROOT_HEADERS) $(SOFT_HEADERS)
# 目标文件（根目录和 soft 目录）
ROOT_OBJECTS=cbd.o indcpa.o kem.o ntt.o poly.o polyvec.o reduce.o symmetric-shake.o verify.o fips202.o
SOFT_OBJECTS=soft/op_ntt.o soft/op_hash.o soft/op_trng.o soft/sha256.o soft/sm3.o
OBJECTS=$(ROOT_OBJECTS) $(SOFT_OBJECTS) 

# 添加 -g 调试选项以便在 Cursor 中设置断点（使用 -O0 禁用优化以便调试）
# 包含当前目录和 soft 目录的头文件路径
CFLAGS=-g -O0 -Wall -Wextra -Wpedantic -Werror -Wredundant-decls -std=c99 -I. -Isoft $(EXTRAFLAGS)

# 测试程序的编译选项（函数名和宏名映射通过 PQCLEAN_NAMESPACE 在 test_kyber.c 中定义）
TEST_CFLAGS=$(CFLAGS) -DPQCLEAN_NAMESPACE=PQCLEAN_MLKEM512_CLEAN

# 测试程序路径
TEST_SRC=test/test_kyber.c
TEST_EXE=test_kyber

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
	$(CC) $(TEST_CFLAGS) -I. $(TEST_SRC) -o $@ -L. -lml-kem-512_clean

# 运行测试
test: $(TEST_EXE)
	./$(TEST_EXE)

clean:
ifneq ($(COMSPEC_ENV),)
	-$(RM) cbd.o indcpa.o kem.o ntt.o poly.o polyvec.o reduce.o symmetric-shake.o verify.o fips202.o 2>nul
	-$(RM) soft\op_ntt.o soft\op_hash.o soft\op_trng.o soft\sha256.o soft\sm3.o 2>nul
else
	-$(RM) $(ROOT_OBJECTS) 2>nul
	-$(RM) $(SOFT_OBJECTS) 2>nul
endif
	-$(RM) $(LIB) 2>nul
	-$(RM) $(TEST_EXE).exe 2>nul
	-$(RM) $(TEST_EXE) 2>nul

# 清理测试程序（make test 生成的文件）
clean-test:
	-$(RM) $(TEST_EXE).exe 2>nul
	-$(RM) $(TEST_EXE) 2>nul
