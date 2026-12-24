#ifndef DW_AHB_DMAC_H
#define DW_AHB_DMAC_H

#include <stdint.h>

#ifndef DMAC_BASE
#define DMAC_BASE 0x40007000UL
#endif

/* Number of channels instantiated (DMAH_NUM_CHANNELS). */
#ifndef DMAC_NUM_CHANNELS
#define DMAC_NUM_CHANNELS 4U
#endif

/* Hardware handshake interface numbers wired to the UART. */
#ifndef DMAC_HS_UART_TX
#define DMAC_HS_UART_TX 1U
#endif

#ifndef DMAC_HS_UART_RX
#define DMAC_HS_UART_RX 2U
#endif

/* AHB master layer used for memory / for the UART's APB bridge. */
#ifndef DMAC_MASTER_MEM
#define DMAC_MASTER_MEM 0U
#endif

#ifndef DMAC_MASTER_PER
#define DMAC_MASTER_PER 0U
#endif

#define DMAC_REG(offset)                                                       \
  (*(volatile uint32_t *)(uintptr_t)(DMAC_BASE + (offset)))

/* Per-channel block: channel n starts at n * 0x58. */
#define DMAC_CH_STRIDE 0x58U
#define DMAC_CH_BASE(ch) ((uint32_t)(ch) * DMAC_CH_STRIDE)

#define DMAC_SAR 0x000U
#define DMAC_DAR 0x008U
#define DMAC_LLP 0x010U
#define DMAC_CTL_L 0x018U
#define DMAC_CTL_H 0x01cU
#define DMAC_SSTAT 0x020U
#define DMAC_DSTAT 0x028U
#define DMAC_SSTATAR 0x030U
#define DMAC_DSTATAR 0x038U
#define DMAC_CFG_L 0x040U
#define DMAC_CFG_H 0x044U
#define DMAC_SGR 0x048U
#define DMAC_DSR 0x050U

/* Interrupt raw / status / mask / clear registers (all 64-bit spaced). */
#define DMAC_RAW_TFR 0x2c0U
#define DMAC_RAW_BLOCK 0x2c8U
#define DMAC_RAW_SRC_TRAN 0x2d0U
#define DMAC_RAW_DST_TRAN 0x2d8U
#define DMAC_RAW_ERR 0x2e0U
#define DMAC_STATUS_TFR 0x2e8U
#define DMAC_STATUS_BLOCK 0x2f0U
#define DMAC_STATUS_ERR 0x308U
#define DMAC_MASK_TFR 0x310U
#define DMAC_MASK_BLOCK 0x318U
#define DMAC_MASK_SRC_TRAN 0x320U
#define DMAC_MASK_DST_TRAN 0x328U
#define DMAC_MASK_ERR 0x330U
#define DMAC_CLEAR_TFR 0x338U
#define DMAC_CLEAR_BLOCK 0x340U
#define DMAC_CLEAR_SRC_TRAN 0x348U
#define DMAC_CLEAR_DST_TRAN 0x350U
#define DMAC_CLEAR_ERR 0x358U
#define DMAC_STATUS_INT 0x360U

#define DMAC_CFG 0x398U
#define DMAC_CH_EN 0x3a0U
#define DMAC_ID 0x3a8U
#define DMAC_TEST 0x3b0U
#define DMAC_COMP_PARAMS_6 0x3c8U
#define DMAC_COMP_ID 0x3f8U

/* CTLx low word. */
#define DMAC_CTL_INT_EN (1U << 0)
#define DMAC_CTL_DST_WIDTH(v) (((uint32_t)(v) & 0x7U) << 1)
#define DMAC_CTL_SRC_WIDTH(v) (((uint32_t)(v) & 0x7U) << 4)
#define DMAC_CTL_DINC(v) (((uint32_t)(v) & 0x3U) << 7)
#define DMAC_CTL_SINC(v) (((uint32_t)(v) & 0x3U) << 9)
#define DMAC_CTL_DST_MSIZE(v) (((uint32_t)(v) & 0x7U) << 11)
#define DMAC_CTL_SRC_MSIZE(v) (((uint32_t)(v) & 0x7U) << 14)
#define DMAC_CTL_TT_FC(v) (((uint32_t)(v) & 0x7U) << 20)
#define DMAC_CTL_DMS(v) (((uint32_t)(v) & 0x3U) << 23)
#define DMAC_CTL_SMS(v) (((uint32_t)(v) & 0x3U) << 25)
#define DMAC_CTL_LLP_DST_EN (1U << 27)
#define DMAC_CTL_LLP_SRC_EN (1U << 28)

/* CTLx high word. */
#define DMAC_CTL_BLOCK_TS(v) ((uint32_t)(v) & 0xfffU)
#define DMAC_CTL_DONE (1U << 12)

/* Transfer widths, in bits: 8 << code. */
#define DMAC_WIDTH_8 0U
#define DMAC_WIDTH_16 1U
#define DMAC_WIDTH_32 2U

/* Address increment mode. */
#define DMAC_ADDR_INC 0U
#define DMAC_ADDR_DEC 1U
#define DMAC_ADDR_FIX 2U

/* Burst transaction length, in items. */
#define DMAC_MSIZE_1 0U
#define DMAC_MSIZE_4 1U
#define DMAC_MSIZE_8 2U
#define DMAC_MSIZE_16 3U
#define DMAC_MSIZE_32 4U

/* Transfer type and flow control. */
#define DMAC_TT_M2M_DMA 0U
#define DMAC_TT_M2P_DMA 1U
#define DMAC_TT_P2M_DMA 2U
#define DMAC_TT_P2P_DMA 3U
#define DMAC_TT_P2M_PER 4U
#define DMAC_TT_P2P_SRC_PER 5U
#define DMAC_TT_M2P_PER 6U
#define DMAC_TT_P2P_DST_PER 7U

/* CFGx low word. */
#define DMAC_CFG_CH_PRIOR(v) (((uint32_t)(v) & 0x7U) << 5)
#define DMAC_CFG_CH_SUSP (1U << 8)
#define DMAC_CFG_FIFO_EMPTY (1U << 9)
#define DMAC_CFG_DST_HS_POL_LOW (1U << 18)
#define DMAC_CFG_SRC_HS_POL_LOW (1U << 19)
#define DMAC_CFG_RELOAD_SRC (1U << 30)
#define DMAC_CFG_RELOAD_DST (1U << 31)

/* CFGx high word. */
#define DMAC_CFG_FCMODE (1U << 0)
#define DMAC_CFG_FIFO_MODE (1U << 1)
#define DMAC_CFG_PROTCTL(v) (((uint32_t)(v) & 0x7U) << 2)
#define DMAC_CFG_SRC_PER(v) (((uint32_t)(v) & 0xfU) << 7)
#define DMAC_CFG_DST_PER(v) (((uint32_t)(v) & 0xfU) << 11)

#define DMAC_CH_BIT(ch) (1U << (ch))
#define DMAC_CH_WE(ch) (1U << ((ch) + 8))

/* Linked list item, laid out exactly as the DMAC fetches it. Unlike the
   register map, the in-memory LLI packs its fields into single words. */
typedef struct dmac_lli {
  uint32_t sar;
  uint32_t dar;
  uint32_t llp; /* next LLI address in [31:2], master select in [1:0] */
  uint32_t ctl_lo;
  uint32_t ctl_hi;
  uint32_t sstat;
  uint32_t dstat;
} __attribute__((aligned(32))) dmac_lli_t;

/* One channel's programming, filled in by the helpers below. */
typedef struct {
  uint32_t sar;
  uint32_t dar;
  uint32_t llp;
  uint32_t ctl_lo;
  uint32_t ctl_hi;
  uint32_t cfg_lo;
  uint32_t cfg_hi;
} dmac_xfer_t;

/* Result of waiting on a channel. */
typedef enum {
  DMAC_OK = 0,
  DMAC_ERR_BUS = 1,
  DMAC_ERR_TIMEOUT = 2,
} dmac_status_t;

uint32_t dmac_read_reg(uint32_t offset);
void dmac_write_reg(uint32_t offset, uint32_t value);
uint32_t dmac_ch_read(uint32_t ch, uint32_t offset);
void dmac_ch_write(uint32_t ch, uint32_t offset, uint32_t value);

void dmac_init(void);
void dmac_reset_channel(uint32_t ch);

/* Descriptor builders. count is in source items, not bytes. */
void dmac_build_mem_to_mem(dmac_xfer_t *x, uint32_t src, uint32_t dst,
                           uint32_t count, uint32_t width, uint32_t msize);
void dmac_build_mem_to_per(dmac_xfer_t *x, uint32_t src, uint32_t per_addr,
                           uint32_t count, uint32_t width, uint32_t msize,
                           uint32_t hs_id);
void dmac_build_per_to_mem(dmac_xfer_t *x, uint32_t per_addr, uint32_t dst,
                           uint32_t count, uint32_t width, uint32_t msize,
                           uint32_t hs_id);

void dmac_start(uint32_t ch, const dmac_xfer_t *x);

/* Start a linked-list transfer; `first` must already be initialised. */
void dmac_start_lli(uint32_t ch, const dmac_lli_t *first, uint32_t cfg_lo,
                    uint32_t cfg_hi);

int dmac_channel_busy(uint32_t ch);
dmac_status_t dmac_wait(uint32_t ch, uint32_t spins);
void dmac_abort(uint32_t ch);

/* Bytes actually moved out of the source so far, for a running channel. */
uint32_t dmac_src_progress(uint32_t ch, uint32_t src_start);

#endif /* DW_AHB_DMAC_H */
