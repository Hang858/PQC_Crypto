/*
 * Copyright (c) 2026 Hang Zhang.
 * State Key Laboratory of Cyberspace Security Defense,
 * Institute of Information Engineering, CAS
 * School of Cyber Security, University of Chinese Academy of Sciences
 *
 * Compile-time configuration, backend selection, embedded SRAM profile,
 * and symbol namespacing for BiT-128, BiT-256, and BiT-512.
 */
#ifndef BIT_CONFIG_H
#define BIT_CONFIG_H

#ifndef BIT_MODE
#define BIT_MODE 128
#endif

#if BIT_MODE != 128 && BIT_MODE != 256 && BIT_MODE != 512
#error "BIT_MODE must be 128, 256, or 512"
#endif

/* Parameter-set variant: 0 = standard (BiT-128/256/512), 1 = compact (BiT-compact-128/256/512). */
#ifndef BIT_VARIANT_COMPACT
#define BIT_VARIANT_COMPACT 0
#endif

#if BIT_VARIANT_COMPACT != 0 && BIT_VARIANT_COMPACT != 1
#error "BIT_VARIANT_COMPACT must be 0 or 1"
#endif

#ifndef BIT_VARIANT_Q128
#define BIT_VARIANT_Q128 0
#endif

#if BIT_VARIANT_Q128 != 0 && BIT_VARIANT_Q128 != 1
#error "BIT_VARIANT_Q128 must be 0 or 1"
#endif

#if BIT_VARIANT_Q128 && (BIT_MODE != 128 || BIT_VARIANT_COMPACT)
#error "BiT-Q128-CBD requires BIT_MODE=128 and BIT_VARIANT_COMPACT=0"
#endif

/* Backwards-compatible alias for BIT_IMPL_AVX -> BIT_BACKEND_AVX2. */
#ifndef BIT_BACKEND_AVX2
#ifdef BIT_IMPL_AVX
#define BIT_BACKEND_AVX2 BIT_IMPL_AVX
#else
#define BIT_BACKEND_AVX2 0
#endif
#endif

#if BIT_BACKEND_AVX2 != 0 && BIT_BACKEND_AVX2 != 1
#error "BIT_BACKEND_AVX2 must be 0 or 1"
#endif

#define BIT_BACKEND_REF (1 - BIT_BACKEND_AVX2)
#define BIT_IMPL_AVX BIT_BACKEND_AVX2

/* Symmetric primitive profile: 1 = FIPS 202 (SHAKE/SHA3), 0 = NGCC ICCS SM3. */
#ifndef BIT_USE_SHAKE
#define BIT_USE_SHAKE 1
#endif

#if BIT_USE_SHAKE != 0 && BIT_USE_SHAKE != 1
#error "BIT_USE_SHAKE must be 0 or 1"
#endif

/* Embedded low-stack profile (streams matrix A one polynomial at a time). */
#ifndef BIT_LOW_STACK
#define BIT_LOW_STACK 0
#endif

#if BIT_LOW_STACK != 0 && BIT_LOW_STACK != 1
#error "BIT_LOW_STACK must be 0 or 1"
#endif

#if BIT_LOW_STACK && BIT_BACKEND_AVX2
#error "BIT_LOW_STACK=1 is supported only on the portable C reference backend"
#endif

#if BIT_MODE != 128 || BIT_VARIANT_COMPACT || BIT_VARIANT_Q128 || BIT_BACKEND_AVX2 || !BIT_USE_SHAKE
#error "PQC_BIT_direct uses the portable SHAKE BiT-fixed std/128 profile"
#endif

/* Wire-format version for the NGCC Q_s = 2^80 domain-separated hardened profile.
 * Keys and signatures produced under v2 are intentionally incompatible with
 * pre-hardened legacy BiT / BiT-compact v1 implementations (even on 256/512
 * modes where key and signature byte lengths coincide). */
#define BIT_WIRE_FORMAT_VERSION 2U

/* Alignment:
 * - On AVX2, 32/64-byte alignment enables aligned 256-bit vector loads/stores.
 * - On portable C / embedded MCUs (ref), natural alignment avoids dynamic stack
 *   realignment (keeping 100% of stack frames static under -fstack-usage). */
#if BIT_BACKEND_AVX2
#define BIT_ALIGN __attribute__((aligned(32)))
#define BIT_ALIGN_64 __attribute__((aligned(64)))
#else
#define BIT_ALIGN
#define BIT_ALIGN_64
#endif

/* Strict C99 compile-time assertion without C11 _Static_assert warnings. */
#define BIT_CONCAT2_(a, b) a##b
#define BIT_CONCAT_(a, b) BIT_CONCAT2_(a, b)
#if defined(__GNUC__) || defined(__clang__)
#define BIT_UNUSED_ATTR __attribute__((unused))
#else
#define BIT_UNUSED_ATTR
#endif
#define BIT_STATIC_ASSERT(cond, msg) \
    typedef char BIT_CONCAT_(bit_static_assert_, msg)[(cond) ? 1 : -1] BIT_UNUSED_ATTR

/* Symbol namespacing: allows linking all variants (std/compact), modes
 * (128/256/512), backends (ref, ref_ls, avx2), and symmetric primitives
 * (shake, sm3) into a single binary with zero symbol collisions. */
#if BIT_BACKEND_AVX2
#define BIT_BACKEND_TAG avx2
#elif BIT_LOW_STACK
#define BIT_BACKEND_TAG ref_ls
#else
#define BIT_BACKEND_TAG ref
#endif

#if BIT_USE_SHAKE
#define BIT_SYM_TAG shake
#else
#define BIT_SYM_TAG sm3
#endif

#if BIT_VARIANT_Q128
#define BIT_MODE_TAG q128
#elif BIT_VARIANT_COMPACT
#if BIT_MODE == 128
#define BIT_MODE_TAG 128c
#elif BIT_MODE == 256
#define BIT_MODE_TAG 256c
#else
#define BIT_MODE_TAG 512c
#endif
#else
#define BIT_MODE_TAG BIT_MODE
#endif

#if BIT_VARIANT_COMPACT
#define BIT_VARIANT_PREFIX_STR "BiT-compact-"
#else
#define BIT_VARIANT_PREFIX_STR "BiT-"
#endif

#define BIT_STR_(x) #x
#define BIT_STR(x) BIT_STR_(x)
#if BIT_VARIANT_Q128
#define BIT_PARAMETER_SET_NAME "BiT-Q128-CBD"
#else
#define BIT_PARAMETER_SET_NAME BIT_VARIANT_PREFIX_STR BIT_STR(BIT_MODE)
#endif
#define BIT_PROFILE_NAME                                                         \
    BIT_PARAMETER_SET_NAME "-v2-" BIT_STR(BIT_BACKEND_TAG) "-"                    \
        BIT_STR(BIT_SYM_TAG)

#define BIT_NS_JOIN5_(a, b, c, d, e) a##b##_##c##_##d##_##e
#define BIT_NS_EVAL5_(a, b, c, d, e) BIT_NS_JOIN5_(a, b, c, d, e)

#ifndef BIT_NAMESPACE
#define BIT_NAMESPACE(s) BIT_NS_EVAL5_(bit, BIT_MODE_TAG, BIT_BACKEND_TAG, BIT_SYM_TAG, s)
#endif

#endif /* BIT_CONFIG_H */
