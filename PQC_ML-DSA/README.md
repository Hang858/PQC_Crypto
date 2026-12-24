# ML-DSA

Implementation of ML-DSA (Module Lattice-Based Digital Signature Algorithm), standardized as NIST FIPS 204. Supports all three security levels (ML-DSA-44, ML-DSA-65, ML-DSA-87) in a single library with runtime level selection.

---

## Buffer Size Reference

Callers must pre-allocate buffers of at least the sizes shown below. Use the `_MAX` constants when the level is not known at allocation time.

| Parameter | ML-DSA-44 | ML-DSA-65 | ML-DSA-87 | MAX Constant |
|-----------|-----------|-----------|-----------|--------------|
| Public key | 1312 B | 1952 B | 2592 B | `MLDSA_PUBLICKEYBYTES_MAX` = 2592 |
| Secret key | 2560 B | 4032 B | 4896 B | `MLDSA_SECRETKEYBYTES_MAX` = 4896 |
| Signature | 2420 B | 3309 B | 4627 B | `MLDSA_SIGNATUREBYTES_MAX` = 4627 |
| Signed message | sig + mlen | sig + mlen | sig + mlen | `MLDSA_SIGNATUREBYTES_MAX` + mlen |

Security levels map to NIST categories: ML-DSA-44 → Level 2, ML-DSA-65 → Level 3, ML-DSA-87 → Level 5.

---

## API Reference

All functions are declared in `include/mldsa.h`. The `level` parameter selects the security level at runtime; valid values are `MLDSA_44`, `MLDSA_65`, and `MLDSA_87` (defined in `include/mldsa.h`).

### Return values

- `0` — success
- `-1` — failure (invalid input, verification failure, or context string too long)

---

### `MLDSA_crypto_sign_keypair`

Generate a public/secret key pair.

```c
int MLDSA_crypto_sign_keypair(mldsa_level_t level, uint8_t *pk, uint8_t *sk);
```

| Parameter | Direction | Description |
|-----------|-----------|-------------|
| `level` | IN | Security level: `MLDSA_44`, `MLDSA_65`, or `MLDSA_87` |
| `pk` | OUT | Public key. Buffer size: at least: `MLDSA_44`- 1312 B, `MLDSA_65`- 1952 B, `MLDSA_87`- 2592 B |
| `sk` | OUT | Secret key. Buffer size: at least: `MLDSA_44`- 2560 B, `MLDSA_65`- 4032 B, `MLDSA_87`- 4896 B |

**Returns:** `0` on success.

---

### `MLDSA_crypto_sign_signature`

Compute a detached signature over a message (no context string).

```c
int MLDSA_crypto_sign_signature(mldsa_level_t level,
                                uint8_t *sig, size_t *siglen,
                                const uint8_t *m, size_t mlen,
                                const uint8_t *sk);
```

| Parameter | Direction | Description |
|-----------|-----------|-------------|
| `level` | IN | Security level: `MLDSA_44`, `MLDSA_65`, or `MLDSA_87` |
| `sig` | OUT | Signature output. Buffer size: at least: `MLDSA_44`- 2420 B, `MLDSA_65`- 3309 B, `MLDSA_87`- 4627 B |
| `siglen` | OUT | Actual number of bytes written to `sig` |
| `m` | IN | Message to sign. No size restriction |
| `mlen` | IN | Length of `m` in bytes |
| `sk` | IN | Secret key produced by `MLDSA_crypto_sign_keypair` |

**Returns:** `0` on success.

---

### `MLDSA_crypto_sign_signature_ctx`

Compute a detached signature with a context string.

```c
int MLDSA_crypto_sign_signature_ctx(mldsa_level_t level,
                                    uint8_t *sig, size_t *siglen,
                                    const uint8_t *m, size_t mlen,
                                    const uint8_t *ctx, size_t ctxlen,
                                    const uint8_t *sk);
```

| Parameter | Direction | Description |
|-----------|-----------|-------------|
| `level` | IN | Security level: `MLDSA_44`, `MLDSA_65`, or `MLDSA_87` |
| `sig` | OUT | Signature output. Buffer size: at least: `MLDSA_44`- 2420 B, `MLDSA_65`- 3309 B, `MLDSA_87`- 4627 B |
| `siglen` | OUT | Actual number of bytes written to `sig` |
| `m` | IN | Message to sign |
| `mlen` | IN | Length of `m` in bytes |
| `ctx` | IN | Context string. May be `NULL` if `ctxlen == 0` |
| `ctxlen` | IN | Length of context string. Must be ≤ 255 |
| `sk` | IN | Secret key |

**Returns:** `0` on success, `-1` if `ctxlen > 255`.

---

### `MLDSA_crypto_sign_verify`

Verify a detached signature (no context string).

```c
int MLDSA_crypto_sign_verify(mldsa_level_t level,
                              const uint8_t *sig, size_t siglen,
                              const uint8_t *m, size_t mlen,
                              const uint8_t *pk);
```

| Parameter | Direction | Description |
|-----------|-----------|-------------|
| `level` | IN | Security level, must match the level used during signing |
| `sig` | IN | Signature to verify |
| `siglen` | IN | Length of `sig` in bytes |
| `m` | IN | Message that was signed |
| `mlen` | IN | Length of `m` in bytes |
| `pk` | IN | Public key corresponding to the signing secret key |

**Returns:** `0` if the signature is valid, `-1` otherwise.

---

### `MLDSA_crypto_sign_verify_ctx`

Verify a detached signature with a context string.

```c
int MLDSA_crypto_sign_verify_ctx(mldsa_level_t level,
                                  const uint8_t *sig, size_t siglen,
                                  const uint8_t *m, size_t mlen,
                                  const uint8_t *ctx, size_t ctxlen,
                                  const uint8_t *pk);
```

| Parameter | Direction | Description |
|-----------|-----------|-------------|
| `level` | IN | Security level: `MLDSA_44`, `MLDSA_65`, or `MLDSA_87` |
| `sig` | IN | Signature to verify |
| `siglen` | IN | Length of `sig` in bytes |
| `m` | IN | Message that was signed |
| `mlen` | IN | Length of `m` in bytes |
| `ctx` | IN | Context string used during signing. May be `NULL` if `ctxlen == 0` |
| `ctxlen` | IN | Length of context string. Must be ≤ 255 |
| `pk` | IN | Public key |

**Returns:** `0` if the signature is valid, `-1` otherwise.

---

### `MLDSA_crypto_sign`

Sign a message and prepend the signature (signed-message format, no context).

```c
int MLDSA_crypto_sign(mldsa_level_t level,
                      uint8_t *sm, size_t *smlen,
                      const uint8_t *m, size_t mlen,
                      const uint8_t *sk);
```

| Parameter | Direction | Description |
|-----------|-----------|-------------|
| `level` | IN | Security level: `MLDSA_44`, `MLDSA_65`, or `MLDSA_87` |
| `sm` | OUT | Signed message (signature ‖ message). Buffer size: at least `MLDSA_SIGNATUREBYTES_MAX + mlen` bytes. May overlap with `m` only if `sm == m` (in-place is supported) |
| `smlen` | OUT | Total bytes written: signature length + `mlen` |
| `m` | IN | Message to sign |
| `mlen` | IN | Length of `m` in bytes |
| `sk` | IN | Secret key |

**Returns:** `0` on success.

---

### `MLDSA_crypto_sign_ctx`

Sign a message with a context string and prepend the signature.

```c
int MLDSA_crypto_sign_ctx(mldsa_level_t level,
                           uint8_t *sm, size_t *smlen,
                           const uint8_t *m, size_t mlen,
                           const uint8_t *ctx, size_t ctxlen,
                           const uint8_t *sk);
```

| Parameter | Direction | Description |
|-----------|-----------|-------------|
| `level` | IN | Security level: `MLDSA_44`, `MLDSA_65`, or `MLDSA_87` |
| `sm` | OUT | Signed message. Buffer size: at least `MLDSA_SIGNATUREBYTES_MAX + mlen` bytes |
| `smlen` | OUT | Total bytes written |
| `m` | IN | Message to sign |
| `mlen` | IN | Length of `m` in bytes |
| `ctx` | IN | Context string. May be `NULL` if `ctxlen == 0` |
| `ctxlen` | IN | Length of context string. Must be ≤ 255 |
| `sk` | IN | Secret key |

**Returns:** `0` on success, `-1` if `ctxlen > 255`.

---

### `MLDSA_crypto_sign_open`

Verify a signed message and recover the original message (no context).

```c
int MLDSA_crypto_sign_open(mldsa_level_t level,
                            uint8_t *m, size_t *mlen,
                            const uint8_t *sm, size_t smlen,
                            const uint8_t *pk);
```

| Parameter | Direction | Description |
|-----------|-----------|-------------|
| `level` | IN | Security level: `MLDSA_44`, `MLDSA_65`, or `MLDSA_87` |
| `m` | OUT | Recovered message. Buffer size: at least `smlen` bytes. May overlap with `sm` |
| `mlen` | OUT | Length of recovered message. Set to `0` on failure |
| `sm` | IN | Signed message produced by `MLDSA_crypto_sign` |
| `smlen` | IN | Length of `sm` in bytes. Must be ≥ signature size |
| `pk` | IN | Public key |

**Returns:** `0` if verification succeeded and message was recovered, `-1` otherwise. On failure, `m` is zeroed.

---

### `MLDSA_crypto_sign_open_ctx`

Verify a signed message with a context string and recover the original message.

```c
int MLDSA_crypto_sign_open_ctx(mldsa_level_t level,
                                uint8_t *m, size_t *mlen,
                                const uint8_t *sm, size_t smlen,
                                const uint8_t *ctx, size_t ctxlen,
                                const uint8_t *pk);
```

| Parameter | Direction | Description |
|-----------|-----------|-------------|
| `level` | IN | Security level: `MLDSA_44`, `MLDSA_65`, or `MLDSA_87` |
| `m` | OUT | Recovered message. Buffer size: at least `smlen` bytes |
| `mlen` | OUT | Length of recovered message. Set to `0` on failure |
| `sm` | IN | Signed message |
| `smlen` | IN | Length of `sm` in bytes |
| `ctx` | IN | Context string used during signing |
| `ctxlen` | IN | Length of context string. Must be ≤ 255 |
| `pk` | IN | Public key |

**Returns:** `0` if verification succeeded, `-1` otherwise. On failure, `m` is zeroed.

---

## Usage Example

```c
#include "api.h"
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#define MLEN 64

void example(void) {
    uint8_t *pk = malloc(MLDSA_PUBLICKEYBYTES_MAX);
    uint8_t *sk = malloc(MLDSA_SECRETKEYBYTES_MAX);
    uint8_t *sig = malloc(MLDSA_SIGNATUREBYTES_MAX);
    uint8_t  msg[MLEN] = { /* ... */ };
    size_t   siglen;

    MLDSA_crypto_sign_keypair(MLDSA_65, pk, sk);
    MLDSA_crypto_sign_signature(MLDSA_65, sig, &siglen, msg, MLEN, sk);
    int ok = MLDSA_crypto_sign_verify(MLDSA_65, sig, siglen, msg, MLEN, pk);

    assert(ok == 0);
    free(pk); free(sk); free(sig);
}
```

---

## Build Instructions

### Prerequisites

- GCC or Clang with C99 support
- GNU Make or BSD Make
- `ar` (archiver, part of binutils)

### Commands

Run from the `platform/pc/` directory:

```bash
cd platform/pc

# Build the static library
make

# Build the library and run tests (10000 iterations, default level ML-DSA-87)
make test

# Remove all build artifacts
make clean
```

To select a different security level for testing, edit `test/test_dilithium.c` and change the `SEC_LEVEL` define:

```c
// #define SEC_LEVEL  MLDSA_44
// #define SEC_LEVEL  MLDSA_65
#define SEC_LEVEL     MLDSA_87   // change this line
```

### Makefile Parameters

| Variable | Default | Description |
|----------|---------|-------------|
| `CC` | `gcc` | C compiler |
| `AR` | (system default) | Archiver for static library |
| `EXTRAFLAGS` | (empty) | Additional compiler flags appended to `CFLAGS` |

### Output

- `platform/pc/libml-dsa-44_clean.a` — static library to link against
- `platform/pc/test_dilithium` (or `test_dilithium.exe` on Windows) — test executable

### Cross-compilation Example

```bash
make CC=arm-none-eabi-gcc AR=arm-none-eabi-ar \
     EXTRAFLAGS="-mcpu=cortex-m4 -mthumb"
```

---

## Project Structure

```
PQC_ML-DSA/
├── include/
│   └── api.h                  # Public API header (include this)
├── core/
│   ├── params_def.h           # mldsa_level_t enum, struct Params
│   ├── params.h / params.c    # Runtime parameter dispatch
│   ├── sign.c                 # Sign / verify implementation
│   ├── poly.h / poly.c        # Polynomial operations (generic)
│   ├── polyvec.h / polyvec.c  # Polynomial vector operations
│   ├── ntt.h / ntt.c          # Number Theoretic Transform
│   ├── reduce.h / reduce.c    # Modular reduction
│   ├── rounding.h / rounding.c# Decompose / hint operations
│   ├── packing.h / packing.c  # Key and signature packing
│   ├── fips202.h / fips202.c  # SHAKE-128 / SHAKE-256 (FIPS 202)
│   ├── symmetric.h            # Hash function macros
│   ├── symmetric-shake.c      # SHAKE-based symmetric primitives
│   ├── poly_def.h             # poly struct + dispatch table
│   ├── mldsa44/               # ML-DSA-44 level-specific code
│   ├── mldsa65/               # ML-DSA-65 level-specific code
│   └── mldsa87/               # ML-DSA-87 level-specific code
└── platform/
    └── pc/
        ├── Makefile
        ├── soft/              # Software implementations of platform ops
        │   ├── op_hash.c      # Hash operator (SHA-256 / SM3)
        │   ├── op_ntt.c       # NTT operator
        │   └── op_trng.c      # Random number generator
        └── test/
            └── test_dilithium.c  # Functional test
```
