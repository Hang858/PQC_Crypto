# PQC_LAC · NGCC PolarLAC

源包为仓库根目录的 `ngcc_lac.zip`，SHA-256 为
`3f040412f95edebf7570a24d7321f0658118d0168ab838f3c8574cbfc3c8863e`。
本目录按编译参数选择一档，默认 128、SM3。API 见 `include/KEM_AlgorithmInstance.h`，
调用者应按同一档位包含 `include` 和 `core/<LEVEL>`，通过四个长度查询函数分配缓冲区。
每个静态库导出相同的符号，一次链接一档。

| LEVEL | 公钥 B | 私钥 B | 密文 B | 共享密钥 B |
| --- | ---: | ---: | ---: | ---: |
| Light | 530 | 1570 | 544 | 16 |
| 128 | 530 | 1570 | 640 | 16 |
| 256 | 1060 | 3140 | 1280 | 32 |
| 512 | 2522 | 6682 | 2970 | 64 |

原仓库的 `../PolarLAC` 保留旧接口和旧编码。旧 128 档的四个长度依次为
544、1120、640、32 字节，密文长度相同也不能混用。双方还须使用相同哈希模式。

## 构建与复测

在本目录运行，依赖 Python 3、GNU Make、C 编译器。测试在临时目录编译压缩包中的代码，
请使用可信的原始压缩包。可用 `ZIP=/绝对路径/ngcc_lac.zip` 覆盖默认位置。

```sh
make pc LEVEL=128 USE_SHAKE=0
make check
make legacy
make model
SANITIZE=1 make model
make -j6 matrix
```

- `make pc` 生成 `platform/pc/build-128-shake0/libpolarlac.a`。PC 默认走操作系统随机源。
- `make check` 独立编译外层 x86 算子版、内层 x86 原版和集成版。四档各取 10 组
  SM3 KAT，核对两份归档向量后逐字节比较 PK、SK、CT、SS 并解封装。
  SHAKE 另在临时副本中统一测试随机源，对相同种子的三份输出进行比较，归档未提供 SHAKE KAT。
  双向互测使用未替换随机源的 SHAKE 参考实现和正式 PC 算子。每档每种哈希进行
  3 对实现 × 2 个方向 × 10 轮，每轮另翻转密文首位，检查两个实现导出的拒绝密钥相同且有别于正常密钥。
- `make legacy` 用旧算法分别链接旧 PC 算子和本目录 PC 算子，三档各双向 20 轮。
  旧版解码器三处循环会读取 `lambda_offset[-1]`。测试仅在两份临时副本中将循环下界改为 0，
  原目录保持不变。该项仅覆盖旧编码下的算子替换。
- `make model` 将固件自测程序与主机 NTT 模型及 SHAKE 寄存器模型链接。四档两种哈希各跑 10 轮。
  模型检查分通道计算、RAM 槽位、变换缩放、分段读写和字节序。真实总线和 DMA 未模拟。
- `make matrix` 构建 8 个 PC 静态库和 24 个 RV32 测试固件，覆盖四档、两种哈希以及 DMA、PIO、全软件三种路径。

## TS300V 测试固件

使用 `riscv-none-elf-gcc`，也可通过 `CROSS_COMPILE` 传入工具链前缀。
默认复用 `../PolarLAC/platform/ts300v/smartchip_sdk` 中的启动代码和头文件，
链接脚本采用 ML-KEM 工程的 128 KiB ILM 和 128 KiB RAM 配置，默认预留 64 KiB 栈。
512 档在 -O2 下的 PKE_Encrypt 单帧为 40032 字节，单帧大小不等于整条调用链峰值。

```sh
make -j6 firmware LEVEL=128 USE_SHAKE=0
make -j6 firmware LEVEL=512 USE_SHAKE=1 USE_DMA=1 NTESTS=100
make -j6 firmware LEVEL=512 USE_SHAKE=1 USE_DMA=0
make -j6 firmware LEVEL=512 USE_SHAKE=1 HW_NTT=0 HW_SHA3=0
```

产物位于 `platform/ts300v/build-<LEVEL>-shake<USE_SHAKE>-hw<HW_NTT><HW_SHA3>-dma<USE_DMA>/`。
可用 `openocd_ts300v_jlink.cfg` 连接 J-Link，以 GDB 加载对应的 PQC_LAC.elf，
在 `lac_done` 处停下。首轮检查完整向量并额外测试改动密文，后续轮次检查密钥一致性。
SM3 使用归档第 0 组，SHAKE 使用外层参考版加测试随机源生成的第 0 组。

| 变量 | 读数 |
| --- | --- |
| lac_status | -1 未完成，0 通过，1 随机源初始化失败，2 密钥生成失败，3 密钥字节不符，4 封装失败，5 密文或共享密钥不符，6 解封装失败，7 隐式拒绝异常 |
| lac_completed | 成功轮数，预期等于 NTESTS |
| lac_keygen_cycles、lac_enc_cycles、lac_dec_cycles | 各阶段累计周期，含测试随机数开销和首轮初始化。首轮额外的拒绝检查单独执行 |
| lac_dma_calls、lac_dma_errors、lac_dma_timeouts | DMA 模式应有传输，后两项预期均为 0。传输失败会尝试 PIO 回退 |

固件使用可复现的测试随机源，不可用于业务密钥。实板验收还需检查状态码、传输计数、周期和栈余量。
当前构建和主机测试无法证明实板速度、整机常数时间或实际 DMA 行为。

## 算子适配

- 默认 SM3 使用已吸收前缀的上下文副本扩展计数器。SHAKE 可选硬件填充、按字展开传输，
  并保留部分读取后的剩余输出，覆盖 512 档的 1368 B 和 30 B 连续请求。
- 七层 256 点 NTT 按余数类分拆，统一映射到 NGCC F 存储顺序。TS300V 使用 16 位数据通道，
  处理 257 和 769 两个模数下的缩放差异。多通道乘法保留第二操作数，PWM7 执行期间累加上一项。
- 复用字宽拷贝与清零、对齐 DMA、四字展开 PIO、有限轮询。硬件 NTT 和 SHAKE 状态共享，
  访问需串行化。切换到其他算法后再次调用本算法前应调用 `polarlac_ntt_init()` 恢复参数。
