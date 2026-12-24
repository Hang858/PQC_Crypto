#include "dw_ahb_dmac.h"

uint32_t dmac_read_reg(uint32_t offset) { return DMAC_REG(offset); }

void dmac_write_reg(uint32_t offset, uint32_t value) {
  DMAC_REG(offset) = value;
}

uint32_t dmac_ch_read(uint32_t ch, uint32_t offset) {
  return DMAC_REG(DMAC_CH_BASE(ch) + offset);
}

void dmac_ch_write(uint32_t ch, uint32_t offset, uint32_t value) {
  DMAC_REG(DMAC_CH_BASE(ch) + offset) = value;
}

void dmac_init(void) {
  uint32_t ch;

  /* Enable the controller, then park every channel and mask all interrupts
     so the tests can poll the raw status registers instead. */
  dmac_write_reg(DMAC_CFG, 1U);

  for (ch = 0U; ch < DMAC_NUM_CHANNELS; ch++) {
    dmac_write_reg(DMAC_CH_EN, DMAC_CH_WE(ch));
  }

  dmac_write_reg(DMAC_MASK_TFR, 0xff00U);
  dmac_write_reg(DMAC_MASK_BLOCK, 0xff00U);
  dmac_write_reg(DMAC_MASK_SRC_TRAN, 0xff00U);
  dmac_write_reg(DMAC_MASK_DST_TRAN, 0xff00U);
  dmac_write_reg(DMAC_MASK_ERR, 0xff00U);

  dmac_write_reg(DMAC_CLEAR_TFR, 0xffU);
  dmac_write_reg(DMAC_CLEAR_BLOCK, 0xffU);
  dmac_write_reg(DMAC_CLEAR_SRC_TRAN, 0xffU);
  dmac_write_reg(DMAC_CLEAR_DST_TRAN, 0xffU);
  dmac_write_reg(DMAC_CLEAR_ERR, 0xffU);
}

void dmac_reset_channel(uint32_t ch) {
  dmac_write_reg(DMAC_CH_EN, DMAC_CH_WE(ch));

  dmac_write_reg(DMAC_CLEAR_TFR, DMAC_CH_BIT(ch));
  dmac_write_reg(DMAC_CLEAR_BLOCK, DMAC_CH_BIT(ch));
  dmac_write_reg(DMAC_CLEAR_SRC_TRAN, DMAC_CH_BIT(ch));
  dmac_write_reg(DMAC_CLEAR_DST_TRAN, DMAC_CH_BIT(ch));
  dmac_write_reg(DMAC_CLEAR_ERR, DMAC_CH_BIT(ch));

  dmac_ch_write(ch, DMAC_LLP, 0U);
  dmac_ch_write(ch, DMAC_CTL_L, 0U);
  dmac_ch_write(ch, DMAC_CTL_H, 0U);
}

void dmac_build_mem_to_mem(dmac_xfer_t *x, uint32_t src, uint32_t dst,
                           uint32_t count, uint32_t width, uint32_t msize) {
  x->sar = src;
  x->dar = dst;
  x->llp = 0U;
  x->ctl_lo = DMAC_CTL_INT_EN | DMAC_CTL_DST_WIDTH(width) |
              DMAC_CTL_SRC_WIDTH(width) | DMAC_CTL_DINC(DMAC_ADDR_INC) |
              DMAC_CTL_SINC(DMAC_ADDR_INC) | DMAC_CTL_DST_MSIZE(msize) |
              DMAC_CTL_SRC_MSIZE(msize) | DMAC_CTL_TT_FC(DMAC_TT_M2M_DMA) |
              DMAC_CTL_DMS(DMAC_MASTER_MEM) | DMAC_CTL_SMS(DMAC_MASTER_MEM);
  x->ctl_hi = DMAC_CTL_BLOCK_TS(count);
  x->cfg_lo = DMAC_CFG_CH_PRIOR(0);
  x->cfg_hi = 0U;
}

void dmac_build_mem_to_per(dmac_xfer_t *x, uint32_t src, uint32_t per_addr,
                           uint32_t count, uint32_t width, uint32_t msize,
                           uint32_t hs_id) {
  x->sar = src;
  x->dar = per_addr;
  x->llp = 0U;
  x->ctl_lo = DMAC_CTL_INT_EN | DMAC_CTL_DST_WIDTH(width) |
              DMAC_CTL_SRC_WIDTH(width) | DMAC_CTL_DINC(DMAC_ADDR_FIX) |
              DMAC_CTL_SINC(DMAC_ADDR_INC) | DMAC_CTL_DST_MSIZE(msize) |
              //DMAC_CTL_SRC_MSIZE(msize) | DMAC_CTL_TT_FC(DMAC_TT_M2P_DMA) |
			  DMAC_CTL_SRC_MSIZE(msize) | DMAC_CTL_TT_FC(DMAC_TT_M2P_PER) |
              DMAC_CTL_DMS(DMAC_MASTER_PER) | DMAC_CTL_SMS(DMAC_MASTER_MEM);
  x->ctl_hi = DMAC_CTL_BLOCK_TS(count);
  /* Destination uses the UART's hardware handshake; source is memory, so its
     handshake selection is a don't-care and stays hardware. */
  x->cfg_lo = DMAC_CFG_CH_PRIOR(0);
  x->cfg_hi = DMAC_CFG_DST_PER(hs_id) | DMAC_CFG_SRC_PER(hs_id);
}

void dmac_build_per_to_mem(dmac_xfer_t *x, uint32_t per_addr, uint32_t dst,
                           uint32_t count, uint32_t width, uint32_t msize,
                           uint32_t hs_id) {
  x->sar = per_addr;
  x->dar = dst;
  x->llp = 0U;
  x->ctl_lo = DMAC_CTL_INT_EN | DMAC_CTL_DST_WIDTH(width) |
              DMAC_CTL_SRC_WIDTH(width) | DMAC_CTL_DINC(DMAC_ADDR_INC) |
              DMAC_CTL_SINC(DMAC_ADDR_FIX) | DMAC_CTL_DST_MSIZE(msize) |
              DMAC_CTL_SRC_MSIZE(msize) | DMAC_CTL_TT_FC(DMAC_TT_P2M_DMA) |
              DMAC_CTL_DMS(DMAC_MASTER_MEM) | DMAC_CTL_SMS(DMAC_MASTER_PER);
  x->ctl_hi = DMAC_CTL_BLOCK_TS(count);
  x->cfg_lo = DMAC_CFG_CH_PRIOR(0);
  x->cfg_hi = DMAC_CFG_SRC_PER(hs_id) | DMAC_CFG_DST_PER(hs_id);
}

void dmac_start(uint32_t ch, const dmac_xfer_t *x) {
  dmac_reset_channel(ch);

  dmac_ch_write(ch, DMAC_CFG_L, x->cfg_lo);
  dmac_ch_write(ch, DMAC_CFG_H, x->cfg_hi);
  dmac_ch_write(ch, DMAC_SAR, x->sar);
  dmac_ch_write(ch, DMAC_DAR, x->dar);
  dmac_ch_write(ch, DMAC_LLP, x->llp);
  dmac_ch_write(ch, DMAC_CTL_L, x->ctl_lo);
  dmac_ch_write(ch, DMAC_CTL_H, x->ctl_hi);

  dmac_write_reg(DMAC_CH_EN, DMAC_CH_BIT(ch) | DMAC_CH_WE(ch));
}

void dmac_start_lli(uint32_t ch, const dmac_lli_t *first, uint32_t cfg_lo,
                    uint32_t cfg_hi) {
  dmac_reset_channel(ch);

  dmac_ch_write(ch, DMAC_CFG_L, cfg_lo);
  dmac_ch_write(ch, DMAC_CFG_H, cfg_hi);

  /* With LLP_SRC_EN/LLP_DST_EN set, the DMAC fetches SAR/DAR/CTL from the
     first LLI itself; only LLP and the LLP enables have to be preloaded. */
  dmac_ch_write(ch, DMAC_SAR, first->sar);
  dmac_ch_write(ch, DMAC_DAR, first->dar);
  dmac_ch_write(ch, DMAC_LLP,
                (uint32_t)(uintptr_t)first | (uint32_t)DMAC_MASTER_MEM);
  dmac_ch_write(ch, DMAC_CTL_L, first->ctl_lo);
  dmac_ch_write(ch, DMAC_CTL_H, first->ctl_hi);

  dmac_write_reg(DMAC_CH_EN, DMAC_CH_BIT(ch) | DMAC_CH_WE(ch));
}

int dmac_channel_busy(uint32_t ch) {
  return (dmac_read_reg(DMAC_CH_EN) & DMAC_CH_BIT(ch)) != 0U;
}

dmac_status_t dmac_wait(uint32_t ch, uint32_t spins) {
  while (spins-- != 0U) {
    if ((dmac_read_reg(DMAC_RAW_ERR) & DMAC_CH_BIT(ch)) != 0U) {
      dmac_abort(ch);
      dmac_write_reg(DMAC_CLEAR_ERR, DMAC_CH_BIT(ch));
      return DMAC_ERR_BUS;
    }

    /* The channel auto-disables at the end of the transfer; RawTfr is set
       whether or not the interrupt is masked. */
    if ((dmac_read_reg(DMAC_RAW_TFR) & DMAC_CH_BIT(ch)) != 0U &&
        !dmac_channel_busy(ch)) {
      dmac_write_reg(DMAC_CLEAR_TFR, DMAC_CH_BIT(ch));
      dmac_write_reg(DMAC_CLEAR_BLOCK, DMAC_CH_BIT(ch));
      return DMAC_OK;
    }
  }

  dmac_abort(ch);
  return DMAC_ERR_TIMEOUT;
}

int dmac_abort(uint32_t ch) {
  uint32_t guard = 1024U;

  /* Suspend first so the channel drains cleanly, then force it off. */
  dmac_ch_write(ch, DMAC_CFG_L, dmac_ch_read(ch, DMAC_CFG_L) | DMAC_CFG_CH_SUSP);

  while (guard-- != 0U &&
         (dmac_ch_read(ch, DMAC_CFG_L) & DMAC_CFG_FIFO_EMPTY) == 0U) {
  }

  dmac_write_reg(DMAC_CH_EN, DMAC_CH_WE(ch));

  guard = 1024U;
  while (guard-- != 0U && dmac_channel_busy(ch)) {
  }

  dmac_ch_write(ch, DMAC_CFG_L,
                dmac_ch_read(ch, DMAC_CFG_L) & ~DMAC_CFG_CH_SUSP);
  return dmac_channel_busy(ch) ? -1 : 0;
}

uint32_t dmac_src_progress(uint32_t ch, uint32_t src_start) {
  return dmac_ch_read(ch, DMAC_SAR) - src_start;
}
