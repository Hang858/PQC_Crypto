cmake_minimum_required(VERSION 3.10)
project(ML-DSA C)

# 设置C标准为C99
#set(CMAKE_C_COMPILER clang)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# 设置编译标志
# set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O3 -Wall -Wextra -Wpedantic -Werror -Wredundant-decls")

set(PROJECT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../")
set(CORE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../core")
set(PLATFORM_PATH "${CMAKE_CURRENT_SOURCE_DIR}/")

# 头文件包含目录
include_directories(${PROJECT_PATH}/include)
include_directories(${CORE_PATH})
include_directories(${CORE_PATH}/mldsa44)
include_directories(${CORE_PATH}/mldsa65)
include_directories(${CORE_PATH}/mldsa87)
include_directories(${CMAKE_CURRENT_SOURCE_DIR})
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/mem)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/soft)

# 根目录源文件
set(ROOT_SOURCES
    ${CORE_PATH}/mldsa.c
    ${CORE_PATH}/fips202.c
    ${CORE_PATH}/packing.c
    ${CORE_PATH}/poly.c
    ${CORE_PATH}/mldsa44/mldsa44_poly.c
    ${CORE_PATH}/mldsa65/mldsa65_poly.c
    ${CORE_PATH}/mldsa87/mldsa87_poly.c
    ${CORE_PATH}/params.c
    ${CORE_PATH}/mldsa44/mldsa44_params.c
    ${CORE_PATH}/mldsa65/mldsa65_params.c
    ${CORE_PATH}/mldsa87/mldsa87_params.c
    ${CORE_PATH}/polyvec.c
    ${CORE_PATH}/reduce.c
    ${CORE_PATH}/rounding.c
    ${CORE_PATH}/mldsa44/mldsa44_rounding.c
    ${CORE_PATH}/mldsa65/mldsa65_rounding.c
    ${CORE_PATH}/mldsa87/mldsa87_rounding.c
    ${CORE_PATH}/symmetric-shake.c
)

# soft目录源文件
set(SOFT_SOURCES
    ${PLATFORM_PATH}/soft/endian.c
    ${PLATFORM_PATH}/soft/op_ntt.c
    ${PLATFORM_PATH}/soft/op_hash.c
    ${PLATFORM_PATH}/soft/op_trng.c
    ${PLATFORM_PATH}/soft/sha256.c
    ${PLATFORM_PATH}/soft/sm3.c
    ${PLATFORM_PATH}/mem/malloc.c
    ${PLATFORM_PATH}/mem/memops.c
)

# 合并所有源文件
set(ALL_SOURCES ${ROOT_SOURCES} ${SOFT_SOURCES})

# 根目录头文件
# 创建库
add_library(ml-dsa-44_clean STATIC ${ALL_SOURCES})
target_compile_options(ml-dsa-44_clean PRIVATE
    -fstack-usage
)

# 添加测试程序
add_executable(test_dilithium test/test_dilithium.c)

# 链接测试程序与库
target_link_libraries(test_dilithium PRIVATE ml-dsa-44_clean)
