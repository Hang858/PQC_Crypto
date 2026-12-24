cmake_minimum_required(VERSION 3.10)

# ========== 交叉工具链配置（支持玄铁RISC-V平台，固定） ==========
set(TOOLCHAIN_ROOT "/mnt/d/code/PQC-IPALL-LM/Xuantie-900-gcc-linux-5.10.4-glibc-x86_64-V2.6.1/bin")
set(CROSS_PREFIX "riscv64-unknown-linux-gnu-")

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR riscv64)
set(CMAKE_C_COMPILER "${TOOLCHAIN_ROOT}/${CROSS_PREFIX}gcc")
set(CMAKE_AR "${TOOLCHAIN_ROOT}/${CROSS_PREFIX}ar")
set(CMAKE_RANLIB "${TOOLCHAIN_ROOT}/${CROSS_PREFIX}ranlib")
set(CMAKE_STRIP "${TOOLCHAIN_ROOT}/${CROSS_PREFIX}strip")

# 玄铁900架构参数，按需微调
set(RISCV_ARCH_FLAGS "-march=rv64gcxthead -mabi=lp64d")

# =================================================================


project(ml-kem-512 C)

# 设置C标准
# set(CMAKE_C_COMPILER clang)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(PROJECT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../")
set(CORE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../core")
set(PLATFORM_PATH "${CMAKE_CURRENT_SOURCE_DIR}/")

# 头文件包含目录
include_directories(${PROJECT_PATH}/include)
include_directories(${CORE_PATH})
include_directories(${CORE_PATH}/mlkem_512)
include_directories(${CORE_PATH}/mlkem_768)
include_directories(${CORE_PATH}/mlkem_1024)
include_directories(${CMAKE_CURRENT_SOURCE_DIR})
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/mem)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/soft)

# ==================== 核心库文件 ====================
# 根目录 (core/) 中的源文件
set(CORE_SOURCES
    ${CORE_PATH}/cbd.c
    ${CORE_PATH}/fips202.c
    ${CORE_PATH}/indcpa.c
    ${CORE_PATH}/kem.c
    ${CORE_PATH}/ntt.c
    ${CORE_PATH}/poly.c
    ${CORE_PATH}/mlkem_512/mlkem512_poly.c
    ${CORE_PATH}/mlkem_1024/mlkem1024_poly.c
    ${CORE_PATH}/params.c
    ${CORE_PATH}/mlkem_512/mlkem512_params.c
    ${CORE_PATH}/mlkem_768/mlkem768_params.c
    ${CORE_PATH}/mlkem_1024/mlkem1024_params.c
    ${CORE_PATH}/polyvec.c
    ${CORE_PATH}/reduce.c
    ${CORE_PATH}/symmetric-shake.c
    ${CORE_PATH}/verify.c
)

# soft 目录中的源文件（平台特定实现）
set(SOFT_SOURCES
    ${PLATFORM_PATH}/soft/endian.c
    ${PLATFORM_PATH}/soft/op_ntt.c
    ${PLATFORM_PATH}/soft/op_hash.c
    ${PLATFORM_PATH}/soft/op_trng.c
    ${PLATFORM_PATH}/soft/sha256.c
    ${PLATFORM_PATH}/soft/sm3.c
    ${PLATFORM_PATH}/mem/malloc.c
)

# Compiler flags
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2 -Wall -Wextra -Wpedantic ${RISCV_ARCH_FLAGS}")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static")

# 所有源文件
set(ALL_SOURCES ${CORE_SOURCES} ${SOFT_SOURCES})

set (LIB_NAME "mlkem")
# ==================== 创建静态库 ====================
add_library(${LIB_NAME} STATIC ${ALL_SOURCES})
target_compile_options(${LIB_NAME} PRIVATE
    -fstack-usage
)

SET(EXEC_NAME "test_kyber")
add_executable(${EXEC_NAME} ${PLATFORM_PATH}/test_kyber.c)

# 链接库
target_link_libraries(${EXEC_NAME} ${LIB_NAME})

# 测试程序编译选项
target_compile_options(${EXEC_NAME} PRIVATE
    -D_POSIX_C_SOURCE=200809L
    -DPQCLEAN_NAMESPACE=PQCLEAN_MLKEM512_CLEAN 
)
