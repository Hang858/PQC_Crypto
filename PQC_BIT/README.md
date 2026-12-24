# BiT-128 抛物面直采

默认使用 BiT-fixed 的 `std/128/ref/SHAKE` 配置，模数为 7681。公钥、私钥和签名分别为 **1280 / 1760 / 1454 字节**。公共入口为 `sig_keygen`、`sig_sign` 和 `sig_verify`，缓冲区大小请用 `include/params.h` 中的宏或长度查询函数。旧版密钥与签名格式需要用 `PROFILE=legacy` 构建处理。

PC、SCM605 和 TS300V 命令行构建共用 `core/direct`。采样使用 BiT-fixed 的定点直采、细化和整数拒绝，所有正常签名通过同一条路径。KeyGen 和 Verify 逐行展开矩阵，Sign 在首次计算时展开并缓存矩阵供重试使用。ExpandA 按 13 字节一组取出八个 13 位候选，保持三块 SHAKE128 分组及字节序。

## PC 测试

在本目录执行：

```sh
make -C platform/pc check kat
make -C platform/pc sanitize
```

`kat` 输出 `platform/pc/build-fixed/output/KAT_SIG_BiT-128.txt`。当前 BiT-fixed 对照文件的 SHA-256 为 `447afa478523e1d778c612431ab3a9ac9bd83d928db586a54e6903bd75bc5186`。

## PC 性能测试

```sh
FLAGS='-O3 -std=c11 -Wall -Wextra -Wpedantic'
make -C platform/pc BUILD=build-fixed-o3 CFLAGS="$FLAGS" \
  DIRECT_BENCH_ARGS='--repeat 16' benchmark
make -C platform/pc PROFILE=legacy BUILD=build-legacy-o3 CFLAGS="$FLAGS" \
  build-legacy-o3/benchmark
./platform/pc/build-legacy-o3/benchmark --repeat 16
```

每条输出是该轮 KeyGen / Sign / Verify 的平均单次耗时，单位为 ns。每轮 `--repeat 16` 做 512 次 KeyGen、8192 次 Sign 和 8192 次 Verify，包含系统随机数和完整签名重试。正式比较可先预热，再交替执行两个二进制并取多轮中位数。SCM605 的 Linux 板端可在该平台用同一条 Make 命令，把路径改成 `platform/scm605`。

Apple Silicon / Apple Clang 21 / `-O3` 本机开发测量如下。三套二进制预热后轮换执行，共六轮，每轮 1024 次 KeyGen 和 16384 次 Sign / Verify。表中是各轮平均值的中位数，单位为 μs/op。

| 实现 | KeyGen | Sign | Verify |
|---|---:|---:|---:|
| 旧直采版 | 37.633 | 116.399 | 20.750 |
| std/128，原 ExpandA | 38.387 | 120.979 | 23.512 |
| std/128，优化 ExpandA | 36.454 | 118.961 | 21.416 |

## TS300V 性能测试

```sh
make -C platform/ts300v BUILD_DIR=build-fixed-soft PERFTIMES=32 HW_SHA3=0 HW_NTT=0
make -C platform/ts300v BUILD_DIR=build-fixed-sha3 PERFTIMES=32 HW_SHA3=1 HW_NTT=0
```

连接 J-Link 后，在一个终端运行 `make -C platform/ts300v openocd`，另一个终端运行：

```sh
make -C platform/ts300v BUILD_DIR=build-fixed-soft PERFTIMES=32 HW_SHA3=0 HW_NTT=0 debug
```

在 GDB 中执行：

```gdb
break bit_bench_done
continue
print bit_bench_results
```

`status == 0` 时，三个总计除以 `iterations` 即得到 cycles/op。按板上实际主频换算延迟，例如 20 MHz 时，cycles/op 除以 20,000 得到毫秒。每种优化配置用独立构建目录。修改 `PERFTIMES`、`OPT` 或板端选项后使用新的构建目录。

std/128 的全硬件构建命令如下。启动时先用软件参考实现检查硬件 NTT、INTT 和点乘，然后执行计时循环。

```sh
make -C platform/ts300v PROFILE=fixed HW_SHA3=1 HW_NTT=1 HW_DMA=1 \
  PERFTIMES=1000 BUILD_DIR=build-fixed-hw-dma-1000
```

`HW_DMA=1` 用 DMA 搬入 NTT 输入和旋转因子，结果由 CPU 读回。用 `HW_DMA=0` 和独立构建目录可测 CPU 搬运的对照。DMA 版结束后可在 GDB 检查 `bit_dma_calls`、`bit_dma_timeouts` 和 `bit_dma_bus_errors`。旧版硬 NTT 使用 `PROFILE=legacy HW_NTT=1`。板端当前 `OP_trng` 使用计数器播种的 `rand()`，仅用于性能实验。

[旧版接入说明](INTEGRATION.md) · [旧版内存和性能记录](MEMORY_PERFORMANCE.md)
