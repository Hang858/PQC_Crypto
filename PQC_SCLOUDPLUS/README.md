# PQC_SCLOUDPLUS

## Overview

Self-contained SCloud+ (`SHAKE-packed10`, `q = 2^10`) KEM module supporting runtime selection among `128`, `192`, and `256`-bit parameter sets on both PC and SmartChip TS300V (RV32IMAC).

## Supported Parameters

| Level | Algorithm | Public key | Secret key | Ciphertext | Shared secret |
| --- | --- | ---: | ---: | ---: | ---: |
| `SCLOUDPLUS_128` | `Scloudplus-128-SHAKE-packed10` | 6096 bytes | 7440 bytes | 6160 bytes | 16 bytes |
| `SCLOUDPLUS_192` | `Scloudplus-192-SHAKE-packed10` | 11456 bytes | 13872 bytes | 12645 bytes | 24 bytes |
| `SCLOUDPLUS_256` | `Scloudplus-256-SHAKE-packed10` | 16296 bytes | 19680 bytes | 17925 bytes | 32 bytes |

## Build

### PC
```sh
cd platform/pc
make clean && make test
```

### TS300V (RV32IMAC, HW SHA3 + HW 8x8 Matrix Multiplier, 2 KB stack)
```sh
cd platform/ts300
make            # Benchmark firmware (128 / 192 / 256)
make USE_UART=1 # UART firmware
```
