# Shared std/128 targets for the PC and SCM605 platforms.
option(BIT_SANITIZE "Enable ASan and UBSan for tests" OFF)
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(-Wall -Wextra -Wpedantic)
    if(BIT_SANITIZE)
        add_compile_options(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(BIT_OPERATOR_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE PATH "OP interface include directory")
set(BIT_TRNG_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/soft/op_trng.c" CACHE FILEPATH "OP_trng implementation")
set(DIRECT_CORE "${ROOT}/core/direct")
set(DIRECT_MODULES bounds fips202 key_pack ntt_7681 parabola_ref parabola_response
    poly_common poly_ref sig_codec sign_api sign_core spectral symmetric verify_core)
foreach(module IN LISTS DIRECT_MODULES)
    list(APPEND DIRECT_SOURCES "${DIRECT_CORE}/${module}.c")
endforeach()

add_library(pqc_bit STATIC ${DIRECT_SOURCES} "${ROOT}/core/common/randombytes.c"
    "${ROOT}/core/common/signature_api.c" "${BIT_TRNG_SOURCE}")
target_include_directories(pqc_bit PUBLIC "${ROOT}/include"
    PRIVATE "${BIT_OPERATOR_INCLUDE_DIR}" "${ROOT}/include/bit_direct" soft)
if(WIN32)
    target_link_libraries(pqc_bit PUBLIC bcrypt)
endif()

if(BUILD_TESTING)
    add_executable(test_bit_correctness "${CMAKE_CURRENT_SOURCE_DIR}/../pc/test/test_direct_api.c")
    target_include_directories(test_bit_correctness PRIVATE "${BIT_OPERATOR_INCLUDE_DIR}")
    target_link_libraries(test_bit_correctness PRIVATE pqc_bit)
    add_test(NAME bit_correctness COMMAND test_bit_correctness)

    add_executable(test_bit_benchmark test/benchmark.c)
    target_compile_definitions(test_bit_benchmark PRIVATE BIT_BENCH_PRODUCTION=1)
    target_link_libraries(test_bit_benchmark PRIVATE pqc_bit)
    add_test(NAME bit_benchmark COMMAND test_bit_benchmark)
endif()

add_executable(bit_kat EXCLUDE_FROM_ALL test/KAT_SIG.c test/reference/drng.c
    test/reference/op_trng_kat.c soft/op_hash.c soft/sha256.c soft/sm3.c soft/endian.c)
target_include_directories(bit_kat PRIVATE "${BIT_OPERATOR_INCLUDE_DIR}" soft test/reference)
target_link_libraries(bit_kat PRIVATE pqc_bit)
