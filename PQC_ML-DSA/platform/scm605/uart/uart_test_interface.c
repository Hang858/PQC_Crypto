#include <stdint.h>
#include <string.h>
#include "uart_test_interface.h"
#include "uart.h"
#include "my_log.h"
/****************************************************************************
 * 全局缓冲区定义
 ***************************************************************************/
static uint8_t uart_rx_buf[UART_RX_BUF_LEN];  // UART接收缓冲区
static uint8_t uart_tx_buf[UART_TX_BUF_LEN];  // UART发送缓冲区
static uint16_t rx_idx = 0;                   // 接收缓冲区索引

/****************************************************************************
 * 通用工具函数（非静态，供外部调用）
 ***************************************************************************/
/**
 * @brief 计算缓冲区数据的异或校验值
 * @param pbuf 数据缓冲区指针
 * @param len 数据长度
 * @return 异或校验结果
 */
uint8_t calc_xor(uint8_t *pbuf, uint16_t len)
{
    uint8_t xor_sum = 0;
    for (uint16_t i = 0; i < len; i++)
    {
        xor_sum ^= pbuf[i];
    }
    return xor_sum;
}

/**
 * @brief 小端2字节转uint16
 * @param p 2字节数据指针
 * @return 转换后的uint16值
 */
uint16_t le16_to_u16(uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

/**
 * @brief uint16转小端2字节
 * @param dat 要转换的uint16值
 * @param p 输出2字节数据指针
 */
void u16_to_le16(uint16_t dat, uint8_t *p)
{
    p[0] = (dat & 0x00FF);
    p[1] = ((dat >> 8) & 0x00FF);
}

uint16_t get_u16_from_buf(uint8_t *p)
{
    return (uint16_t)p[1] | ((uint16_t)p[0] << 8);
}

void store_u16_to_buf(uint16_t dat, uint8_t *p)
{
    p[1] = (dat & 0x00FF);
    p[0] = ((dat >> 8) & 0x00FF);
}

/****************************************************************************
 * 底层UART接口（用户需实现硬件相关逻辑）
 ***************************************************************************/
//extern void UART_SendData(uint8_t *data, uint16_t len);
//extern uint8_t UART_GetOneByte(uint8_t *ch);

/****************************************************************************
 * ====================== 10种算法业务逻辑实现（全编译条件）====================
 ***************************************************************************/

/************************ ALG 0x00 : ML-KEM ************************/
#if ENABLE_ALG_MLKEM
#include "mlkem.h"
#define ALG_ID 0x00

/* 公钥/私钥/密文/共享密钥长度表（对应不同安全等级）*/
const uint16_t mlkem_pk_len[]   = {800, 1184, 1568};
const uint16_t mlkem_sk_len[]   = {1632, 2400, 3168};
const uint16_t mlkem_ct_len[]   = {800, 1184, 1568};
const uint16_t mlkem_ss_len[]   = {32, 32, 32};

/**
 * @brief ML-KEM算法业务处理（CMD:0x00~0x03 共4个接口）
 * CMD00: 初始化
 * CMD01: 生成密钥对
 * CMD02: 封装
 * CMD03: 解封装
 * @param cmd 命令号
 * @param dat_in 输入数据缓冲区
 * @param in_len 输入数据长度
 * @param dat_out 输出数据缓冲区
 * @param out_len 输出数据长度（输出参数）
 * @return 执行结果：ERR_SUCCESS/ERR_FAIL
 */
static int mlkem_proc(uint8_t cmd, uint8_t *dat_in, uint16_t in_len, uint8_t *dat_out, uint16_t *out_len)
{
    uint8_t level;
    uint16_t offset = 0;
    uint8_t *p_pk, *p_sk, *p_ct;
    *out_len = 0;

    switch (cmd)
    {
        case 0x00:
            // 00: 算法初始化（无参数）
            return MLKEM_init() ? ERR_FAIL : ERR_SUCCESS;

        case 0x01:
            // 01: 生成密钥对 [1B等级][PK+SK]
            if (in_len != 1)
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            if (MLKEM_crypto_kem_keypair(level, dat_out, dat_out + mlkem_pk_len[level]))
            {
                return ERR_FAIL;
            }
            *out_len = mlkem_pk_len[level] + mlkem_sk_len[level];
            break;

        case 0x02:
            // 02: 封装 [1B等级][PK][CT+SS]
            if (in_len < 1)
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            if ((offset + mlkem_pk_len[level]) != in_len)
            {
                return ERR_FAIL;
            }
            p_pk = dat_in + offset;
            if (MLKEM_crypto_kem_enc(level, dat_out, dat_out + mlkem_ct_len[level], p_pk))
            {
                return ERR_FAIL;
            }
            *out_len = mlkem_ct_len[level] + mlkem_ss_len[level];
            break;

        case 0x03:
            // 03: 解封装 [1B等级][CT][SK][SS]
            if (in_len < 1)
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            if ((offset + mlkem_ct_len[level] + mlkem_sk_len[level]) != in_len)
            {
                return ERR_FAIL;
            }
            p_ct = dat_in + offset;
            p_sk = dat_in + offset + mlkem_ct_len[level];
            if (MLKEM_crypto_kem_dec(level, dat_out, p_ct, p_sk))
            {
                return ERR_FAIL;
            }
            *out_len = mlkem_ss_len[level];
            break;

        default:
            return ERR_FAIL;
    }
    return ERR_SUCCESS;
}

#elif ENABLE_ALG_FRODOKEM
#include "frodokem_api.h"
#define ALG_ID 0x01

/* 公钥/私钥/密文/共享密钥长度表（对应不同安全等级）*/
const uint16_t frodokem_pk_len[] = {9616, 15632, 21520};
const uint16_t frodokem_sk_len[] = {19888, 31296, 43088};
const uint16_t frodokem_ct_len[] = {9752, 15792, 21696};
const uint16_t frodokem_ss_len[] = {16, 24, 32};

/**
 * @brief FrodoKEM算法业务处理
 * CMD00: 生成密钥对
 * CMD01: 加密封装（生成CT + SS）
 * CMD02: 解密解封装（生成SS）
 * @param cmd 命令字
 * @param dat_in 输入数据缓冲区
 * @param in_len 输入数据长度
 * @param dat_out 输出数据缓冲区
 * @param out_len 输出数据长度（输出参数）
 * @return 执行结果：ERR_SUCCESS/ERR_FAIL
 */
static int frodokem_proc(uint8_t cmd, uint8_t *dat_in, uint16_t in_len, uint8_t *dat_out, uint16_t *out_len)
{
    uint8_t level;
    uint16_t offset = 0;
    uint8_t *p_pk, *p_sk, *p_ct;
    *out_len = 0;

    switch (cmd)
    {
        case 0x00:
            // 00: 生成密钥对 [1B等级][PK+SK]
            if (in_len != 1)
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            if (crypto_kem_keypair(level, dat_out, dat_out + frodokem_pk_len[level]))
            {
                return ERR_FAIL;
            }
            *out_len = frodokem_pk_len[level] + frodokem_sk_len[level];
            break;

        case 0x01:
            // 01: 封装 [1B等级][PK][CT+SS]
            if (in_len < 1)
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            if ((offset + frodokem_pk_len[level]) != in_len)
            {
                return ERR_FAIL;
            }
            p_pk = dat_in + offset;
            if (crypto_kem_enc(level, dat_out, dat_out + frodokem_ct_len[level], p_pk))
            {
                return ERR_FAIL;
            }
            *out_len = frodokem_ct_len[level] + frodokem_ss_len[level];
            break;

        case 0x02:
            // 02: 解封装 [1B等级][CT][SK][SS]
            if (in_len < 1)
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            if ((offset + frodokem_ct_len[level] + frodokem_sk_len[level]) != in_len)
            {
                return ERR_FAIL;
            }
            p_ct = dat_in + offset;
            p_sk = dat_in + offset + frodokem_ct_len[level];
            if (crypto_kem_dec(level, dat_out, p_ct, p_sk))
            {
                return ERR_FAIL;
            }
            *out_len = frodokem_ss_len[level];
            break;

        default:
            return ERR_FAIL;
    }
    return ERR_SUCCESS;
}

/************************ ALG 0x02 : PolarLAC ************************/
#elif ENABLE_ALG_POLARLAC
#include "polarlac.h"
#define ALG_ID 0x02

/* 公钥/私钥/密文/共享密钥长度表（对应不同安全等级）*/
const uint16_t polarlac_pk_len[] = {352, 704, 1056};
const uint16_t polarlac_sk_len[] = {720, 1440, 2144};
const uint16_t polarlac_ct_len[] = {424, 848, 1280};
const uint16_t polarlac_ss_len[] = {32, 32, 32};

/**
 * @brief PolarLAC算法业务处理（CMD:0x00~0x03 共4个接口）
 * CMD00: KEM生成密钥对
 * CMD01: KEM加密封装
 * CMD02: KEM解密解封装
 * @param cmd 命令字
 * @param dat_in 输入数据缓冲区
 * @param in_len 输入数据长度
 * @param dat_out 输出数据缓冲区
 * @param out_len 输出数据长度（输出参数）
 * @return 执行结果：ERR_SUCCESS/ERR_FAIL
 */
static int polarlac_proc(uint8_t cmd, uint8_t *dat_in, uint16_t in_len, uint8_t *dat_out, uint16_t *out_len)
{
    uint8_t level;
    uint16_t offset = 0;
    uint8_t *p_pk, *p_sk, *p_ct;
    *out_len = 0;

    switch (cmd)
    {
        case 0x00:
            // 00: 生成密钥对 [1B等级][PK+SK]
            if (in_len != 1)
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            if (polarlac_crypto_kem_keypair(level, dat_out, dat_out + polarlac_pk_len[level]))
            {
                return ERR_FAIL;
            }
            *out_len = polarlac_pk_len[level] + polarlac_sk_len[level];
            break;

        case 0x01:
            // 01: 封装 [1B等级][PK][CT+SS]
            if (in_len < 1)
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            if ((offset + polarlac_pk_len[level]) != in_len)
            {
                return ERR_FAIL;
            }
            p_pk = dat_in + offset;
            if (polarlac_crypto_kem_enc(level, dat_out, dat_out + polarlac_ct_len[level], p_pk))
            {
                return ERR_FAIL;
            }
            *out_len = polarlac_ct_len[level] + polarlac_ss_len[level];
            break;

        case 0x02:
            // 02: 解封装 [1B等级][CT][SK][SS]
            if (in_len < 1)
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            if ((offset + polarlac_ct_len[level] + polarlac_sk_len[level]) != in_len)
            {
                return ERR_FAIL;
            }
            p_ct = dat_in + offset;
            p_sk = dat_in + offset + polarlac_ct_len[level];
            if (polarlac_crypto_kem_dec(level, dat_out, p_ct, p_sk))
            {
                return ERR_FAIL;
            }
            *out_len = polarlac_ss_len[level];
            break;

        default:
            return ERR_FAIL;
    }
    return ERR_SUCCESS;
}

/************************ ALG 0x03 : DAWN ************************/
#elif ENABLE_ALG_DAWN
#include "dawn.h"
#define ALG_ID 0x03

/**
 * @brief DAWN算法业务处理
 * CMD00: 初始化
 * CMD01: 生成密钥对
 * CMD02: 加密封装
 * CMD03: 解密解封装
 * @param cmd 命令字
 * @param dat_in 输入数据缓冲区
 * @param in_len 输入数据长度
 * @param dat_out 输出数据缓冲区
 * @param out_len 输出数据长度（输出参数）
 * @return 执行结果：ERR_SUCCESS/ERR_FAIL
 */
static int dawn_proc(uint8_t cmd, uint8_t *dat_in, uint16_t in_len, uint8_t *dat_out, size_t *out_len)
{
    uint16_t dim_n;
    *out_len = 0;
    
    switch (cmd)
    {
        case 0x00: 
            // DAWN初始化（无输入参数）
            if (in_len != 0)
            {
                return ERR_FAIL;
            }
            return DAWN_init() ? ERR_FAIL : ERR_SUCCESS;

        case 0x01:  
            // 生成密钥对 [2B维度n]
            if (in_len != 2)
            {
                return ERR_FAIL;
            }
            dim_n = get_u16_from_buf(dat_in);
            if (DAWN_KeyGen(dim_n, dat_out, dat_out + 128, dat_out + 256, dat_out + 384, dat_out + 512))
            {
                return ERR_FAIL;
            }
            *out_len = 544;  // 128(pk) + 128(k) + 128(f) + 128(f2) + 32(H_pk)
            break;

        case 0x02:  
            // 加密封装 [2B维度n][PK][随机数]
            if (in_len < 2 + 128)
            {
                return ERR_FAIL;   // 连 n + PK 都不够，读下去会越界
            }
            dim_n = get_u16_from_buf(dat_in);
            if (DAWN_Enc(dim_n, dat_out, dat_out + 128, dat_in + 2))  // 修正原代码bug：dim → dim_n
            {
                return ERR_FAIL;
            }
            *out_len = 160;  // 128(c) + 32(K)
            break;

        case 0x03:  
            // 解密解封装 [2B维度n][CT][PK][k][f][f2][H_pk]
            // 2 + 128(CT) + 128(PK) + 128(k) + 128(f) + 128(f2) + 32(H_pk) = 674
            if (in_len < 674)
            {
                return ERR_FAIL;
            }
            dim_n = get_u16_from_buf(dat_in);
            if (DAWN_Dec(dim_n, dat_in + 2, dat_out, dat_in + 130, dat_in + 258, dat_in + 386, dat_in + 514, dat_in + 642))
            {
                return ERR_FAIL;
            }
            *out_len = 32;  // 32(K)
            break;

        default: 
            return ERR_FAIL;
    }
    return ERR_SUCCESS;
}

/************************ ALG 0x04 : SCloud+ ************************/
#elif ENABLE_ALG_SCLOUDPLUS
#include "scloudplus_api.h"
#define ALG_ID 0x04

/* 公钥/私钥/密文/共享密钥长度表（对应不同安全等级）*/
const uint16_t scloudplus_pk_len[] = {7216, 11152, 18760};
const uint16_t scloudplus_sk_len[] = {8480, 13008, 21904};
const uint16_t scloudplus_ct_len[] = {5456, 10832, 16916};
const uint16_t scloudplus_ss_len[] = {16, 24, 32};

/**
 * @brief SCloud+算法业务处理（CMD:0x00~0x03 共4个接口）
 * CMD00: 初始化
 * CMD01: 生成密钥对
 * CMD02: 封装
 * CMD03: 解封装
 * @param cmd 命令号
 * @param dat_in 输入数据缓冲区
 * @param in_len 输入数据长度
 * @param dat_out 输出数据缓冲区
 * @param out_len 输出数据长度（输出参数）
 * @return 执行结果：ERR_SUCCESS/ERR_FAIL
 */
static int scloudplus_proc(uint8_t cmd, uint8_t *dat_in, uint16_t in_len, uint8_t *dat_out, uint16_t *out_len)
{
    uint8_t level;
    uint16_t offset = 0;
    uint8_t *p_pk, *p_sk, *p_ct;
    *out_len = 0;

    switch (cmd)
    {
        case 0x00:
            // 00: 生成密钥对 [1B等级][PK+SK]
            if (in_len != 1)
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            if (crypto_kem_keypair(level, dat_out, dat_out + scloudplus_pk_len[level]))
            {
                return ERR_FAIL;
            }
            *out_len = scloudplus_pk_len[level] + scloudplus_sk_len[level];
            break;

        case 0x01:
            // 01: 封装 [1B等级][PK][CT+SS]
            if (in_len < 1)
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            if ((offset + scloudplus_pk_len[level]) != in_len)
            {
                return ERR_FAIL;
            }
            p_pk = dat_in + offset;
            if (crypto_kem_enc(level, dat_out, dat_out + scloudplus_ct_len[level], p_pk))
            {
                return ERR_FAIL;
            }
            *out_len = scloudplus_ct_len[level] + scloudplus_ss_len[level];
            break;

        case 0x02:
            // 02: 解封装 [1B等级][CT][SK][SS]
            if (in_len < 1)
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            if ((offset + scloudplus_ct_len[level] + scloudplus_sk_len[level]) != in_len)
            {
                return ERR_FAIL;
            }
            p_ct = dat_in + offset;
            p_sk = dat_in + offset + scloudplus_ct_len[level];
            if (crypto_kem_dec(level, dat_out, p_ct, p_sk))
            {
                return ERR_FAIL;
            }
            *out_len = scloudplus_ss_len[level];
            break;

        default:
            return ERR_FAIL;
    }
    return ERR_SUCCESS;
}

/************************ ALG 0x05 : HQC ************************/
#elif ENABLE_ALG_HQC
#include "HQC_API.h"
#define ALG_ID 0x05

/* 公钥/私钥/密文/共享密钥长度（固定值）*/
#define HQC_PK_LEN 2241
#define HQC_SK_LEN 2321
#define HQC_CT_LEN 4433
#define HQC_SS_LEN 32

/**
 * @brief HQC算法业务处理（CMD:0x00~0x03 共4个接口）
 * CMD00: 生成密钥对
 * CMD01: 加密封装
 * CMD02: 解密解封装
 * @param cmd 命令字
 * @param dat_in 输入数据缓冲区
 * @param in_len 输入数据长度
 * @param dat_out 输出数据缓冲区
 * @param out_len 输出数据长度（输出参数）
 * @return 执行结果：ERR_SUCCESS/ERR_FAIL
 */
static int hqc_proc(uint8_t cmd, uint8_t *dat_in, uint16_t in_len, uint8_t *dat_out, uint16_t *out_len)
{
    uint16_t offset = 0;
    uint8_t *p_pk, *p_sk, *p_ct;
    *out_len = 0;

    switch (cmd)
    {
        case 0x00:
            // 00: 生成密钥对 [PK+SK]
            if (in_len != 0)
            {
                return ERR_FAIL;
            }
            if (crypto_kem_keypair(dat_out, dat_out + HQC_PK_LEN))
            {
                return ERR_FAIL;
            }
            *out_len = HQC_PK_LEN + HQC_SK_LEN;
            break;

        case 0x01:
            // 01: 封装 [PK][CT+SS]
            if (in_len != HQC_PK_LEN)
            {
                return ERR_FAIL;
            }
            p_pk = dat_in + offset;
            if (crypto_kem_enc(dat_out, dat_out + HQC_CT_LEN, p_pk))
            {
                return ERR_FAIL;
            }
            *out_len = HQC_CT_LEN + HQC_SS_LEN;
            break;

        case 0x02:
            // 02: 解封装 [CT][SK][SS]
            if (in_len != HQC_CT_LEN + HQC_SK_LEN)
            {
                return ERR_FAIL;
            }
            p_ct = dat_in + offset;
            p_sk = dat_in + offset + HQC_CT_LEN;
            if (crypto_kem_dec(dat_out, p_ct, p_sk))
            {
                return ERR_FAIL;
            }
            *out_len = HQC_SS_LEN;
            break;

        default:
            return ERR_FAIL;
    }
    return ERR_SUCCESS;
}

/************************ ALG 0x06 : ML-DSA (签名) ************************/
#elif ENABLE_ALG_MLDSA
#include "mldsa.h"
#define ALG_ID 0x06

/* 公钥/私钥/签名长度表（对应不同安全等级）*/
const uint16_t mldsa_pk_len[]  = {1312, 1952, 2592};
const uint16_t mldsa_sk_len[]  = {2560, 4032, 4896};
const uint16_t mldsa_sig_len[] = {2420, 3309, 4627};

/**
 * @brief ML-DSA算法业务处理（CMD:0x00~0x0A 共10个接口）
 * CMD00: 初始化
 * CMD01: 生成密钥对
 * CMD02: 带ctx签名生成
 * CMD03: 带ctx签名验证
 * @param cmd 命令号
 * @param dat_in 输入数据缓冲区
 * @param in_len 输入数据长度
 * @param dat_out 输出数据缓冲区
 * @param out_len 输出数据长度（输出参数）
 * @return 执行结果：ERR_SUCCESS/ERR_FAIL
 */
static int mldsa_proc(uint8_t cmd, uint8_t *dat_in, uint16_t in_len, uint8_t *dat_out, size_t *out_len)
{
    uint8_t level;
    uint16_t offset = 0, msglen, ctxlen, siglen;
    uint8_t *p_msg, *p_sk, *p_pk, *p_sig, *p_ctx;
    *out_len = 0;

    switch (cmd)
    {
        case 0x00:
            // 00: 算法初始化（无参数）
            return MLDSA_init() ? ERR_FAIL : ERR_SUCCESS;

        case 0x01:
            // 01: 生成密钥对 [1B等级][PK+SK]
            if (in_len != 1)
            {
                
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                
                return ERR_FAIL;
            }
            
            if (MLDSA_crypto_sign_keypair(level, dat_out, dat_out + mldsa_pk_len[level]))
            {
                return ERR_FAIL;
            }
            *out_len = mldsa_pk_len[level] + mldsa_sk_len[level];
            break;

        case 0x02:
            // 02: 带ctx签名生成 [1B等级][1Bctxlen][ctx][2Bmsglen][msg][SK]
            if (in_len < 1 + 1 + 2)
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            ctxlen = dat_in[offset++];//get_u16_from_buf(dat_in + offset);
            //offset += 2;
            p_ctx = dat_in + offset;
            offset += ctxlen;
            msglen = get_u16_from_buf(dat_in + offset);
            offset += 2;
            p_msg = dat_in + offset;
            offset += msglen;
            if ((offset + mldsa_sk_len[level]) != in_len)
            {
                return ERR_FAIL;
            }
            p_sk = dat_in + offset;
            if (MLDSA_crypto_sign_signature_ctx(level, dat_out, out_len, p_msg, msglen, p_ctx, ctxlen, p_sk))
            {
                return ERR_FAIL;
            }
            break;

        case 0x03:
            // 03: 带ctx签名验证 [1B等级][1Bctxlen][ctx][2Bmsglen][msg][sig][PK]
            if (in_len < 1 + 1 + 2 )
            {
                return ERR_FAIL;
            }
            level = dat_in[offset++];
            if (level > 2)
            {
                return ERR_FAIL;
            }
            ctxlen = dat_in[offset++];//get_u16_from_buf(dat_in + offset);
			//offset += 2;
			p_ctx = dat_in + offset;
			offset += ctxlen;

			msglen = get_u16_from_buf(dat_in + offset);
			offset += 2;
			p_msg = dat_in + offset;
			offset += msglen;

			if ((offset + mldsa_sig_len[level] + mldsa_pk_len[level]) != in_len)
			{
				return ERR_FAIL;
			}
            siglen = mldsa_sig_len[level];//get_u16_from_buf(dat_in + offset);
            p_sig = dat_in + offset;
            offset += siglen;


/*            if ((offset + mldsa_pk_len[level]) != in_len)
            {
                return ERR_FAIL;
            }*/
            p_pk = dat_in + offset;
            if (MLDSA_crypto_sign_verify_ctx(level, p_sig, siglen, p_msg, msglen, p_ctx, ctxlen, p_pk))
            {
                return ERR_FAIL;
            }
            break;

        default:
            return ERR_FAIL;
    }
    return ERR_SUCCESS;
}

/************************ ALG 0x07 : SPHINCS+(SLH-DSA) ************************/
#elif ENABLE_ALG_SPHINCS
#include "sphincs.h"
#define ALG_ID 0x07

/* 公钥/私钥/签名长度表（对应不同安全等级）*/
const uint16_t sphincs_pk_len[]  = {32, 48, 64};
const uint16_t sphincs_sk_len[]  = {64, 96, 128};
const uint16_t sphincs_sig_len[] = {17088, 35664, 49856};

/**
 * @brief 获取安全等级对应的数组索引
 * @param lv 安全等级值
 * @return 索引（0/1/2），无效返回0xFF
 */
static uint8_t get_idx(uint8_t lv)
{
    if (lv == 1)
    {
        return 0;
    }
    if (lv == 3)
    {
        return 1;
    }
    if (lv == 5)
    {
        return 2;
    }
    return 0xFF;
}

/**
 * @brief SPHINCS+算法业务处理（CMD:0x00~0x03 共4个接口）
 * CMD00: 生成密钥对
 * CMD01: 基于种子生成密钥对
 * CMD02: 签名生成
 * CMD03: 签名验证
 * @param cmd 命令字
 * @param dat_in 输入数据缓冲区
 * @param in_len 输入数据长度
 * @param dat_out 输出数据缓冲区
 * @param out_len 输出数据长度（输出参数）
 * @return 执行结果：ERR_SUCCESS/ERR_FAIL
 */
static int sphincs_proc(uint8_t cmd, uint8_t *dat_in, uint16_t in_len, uint8_t *dat_out, uint16_t *out_len)
{
    uint8_t lv, idx;
    uint16_t offset = 0, seedlen, msglen, siglen;
    uint8_t *seed, *msg, *sk, *pk, *sig;
    *out_len = 0;

    switch (cmd)
    {
        case 0x00:
            // 生成密钥对 [1B等级]
            if (in_len != 1)
            {
                return ERR_FAIL;
            }
            lv = dat_in[offset++];
            idx = get_idx(lv);
            if (idx == 0xFF)
            {
                return ERR_FAIL;
            }
            if (sphincs_keypair(dat_out, dat_out + sphincs_pk_len[idx], lv))
            {
                return ERR_FAIL;
            }
            *out_len = sphincs_pk_len[idx] + sphincs_sk_len[idx];
            break;

        case 0x01:  
            // 基于种子生成密钥对 [2B种子长度][种子][1B等级]
            if (in_len < 3)
            {
                return ERR_FAIL;
            }
            seedlen = get_u16_from_buf(dat_in + offset);
            offset += 2;
            seed = dat_in + offset;
            offset += seedlen;  // 修正原代码bug：offset += seed → seedlen
            if (offset + 1 != in_len)
            {
                return ERR_FAIL;
            }
            lv = dat_in[offset];
            idx = get_idx(lv);
            if (idx == 0xFF)
            {
                return ERR_FAIL;
            }
            if (sphincs_seed_keypair(dat_out, dat_out + sphincs_pk_len[idx], seed, lv))
            {
                return ERR_FAIL;
            }
            *out_len = sphincs_pk_len[idx] + sphincs_sk_len[idx];
            break;

        case 0x02:  
            // 签名生成 [2B消息长度][消息][SK][1B等级]
            if (in_len < 2 + sphincs_sk_len[0] + 1)
            {
                return ERR_FAIL;
            }
            msglen = get_u16_from_buf(dat_in + offset);
            offset += 2;
            msg = dat_in + offset;
            offset += msglen;
            if (offset + sphincs_sk_len[0] + 1 != in_len)
            {
                return ERR_FAIL;
            }
            sk = dat_in + offset;
            offset += sphincs_sk_len[0];
            lv = dat_in[offset];
            idx = get_idx(lv);
            if (idx == 0xFF)
            {
                return ERR_FAIL;
            }
            siglen = sphincs_sig_len[idx];
            if (sphincs_sign_signature(dat_out, &siglen, msg, msglen, sk, lv))
            {
                return ERR_FAIL;
            }
            *out_len = siglen;
            break;

        case 0x03:  
            // 签名验证 [1B等级][2B签名长度][签名][2B消息长度][消息][PK]
            if (in_len < 1 + 4 + sphincs_pk_len[0])
            {
                return ERR_FAIL;
            }
            lv = dat_in[offset++];
            idx = get_idx(lv);
            if (idx == 0xFF)
            {
                return ERR_FAIL;
            }
            siglen = get_u16_from_buf(dat_in + offset);
            offset += 2;
            sig = dat_in + offset;
            offset += siglen;
            msglen = get_u16_from_buf(dat_in + offset);
            offset += 2;
            msg = dat_in + offset;
            offset += msglen;
            if (offset + sphincs_pk_len[idx] != in_len)
            {
                return ERR_FAIL;
            }
            pk = dat_in + offset;
            if (sphincs_verify_signature(sig, siglen, msg, msglen, pk, lv))
            {
                return ERR_FAIL;
            }
            break;

        default: 
            return ERR_FAIL;
    }
    return ERR_SUCCESS;
}

/************************ ALG 0x08 : SQI-Sign ************************/
#elif ENABLE_ALG_SQISIGN
#include "sqisignapi.h"
#define ALG_ID 0x08

/* 公钥/私钥/签名长度（固定值）*/
#define SQISIGN_PK_LEN 65
#define SQISIGN_SK_LEN 353
#define SQISIGN_SIG_REDUNDANCY 148

/**
 * @brief SQI-Sign算法业务处理（CMD:0x00~0x03 共4个接口）
 * CMD00: 初始化
 * CMD01: 生成密钥对
 * CMD02: 签名生成
 * CMD03: 签名验证
 * @param cmd 命令号
 * @param dat_in 输入数据缓冲区
 * @param in_len 输入数据长度
 * @param dat_out 输出数据缓冲区
 * @param out_len 输出数据长度（输出参数）
 * @return 执行结果：ERR_SUCCESS/ERR_FAIL
 */
static int sqisign_proc(uint8_t cmd, uint8_t *dat_in, uint16_t in_len, uint8_t *dat_out, uint16_t *out_len)
{
    uint16_t offset = 0, msglen, siglen;
    uint8_t *p_msg, *p_sk, *p_pk, *p_sig;
    *out_len = 0;

    switch (cmd)
    {
        case 0x00:
            // 00: 生成密钥对 [PK+SK]
            if (in_len != 0)
            {
                return ERR_FAIL;
            }
            if (crypto_sign_keypair(dat_out, dat_out + SQISIGN_PK_LEN))
            {
                return ERR_FAIL;
            }
            *out_len = SQISIGN_PK_LEN + SQISIGN_SK_LEN;
            break;

        case 0x01:
            // 01: 签名生成 [2Bmsglen][msg][SK][sig]
            if (in_len < 2)
            {
                return ERR_FAIL;
            }
            msglen = get_u16_from_buf(dat_in + offset);
            offset += 2;
            p_msg = dat_in + offset;
            offset += msglen;
            if ((offset + SQISIGN_SK_LEN) != in_len)
            {
                return ERR_FAIL;
            }
            p_sk = dat_in + offset;
            if (crypto_sign(dat_out, (unsigned long long *)out_len, p_msg, msglen, p_sk))
            {
                return ERR_FAIL;
            }
            break;

        case 0x02:
            // 02: 签名验证 [2Bsiglen][sig][2Bmsglen][msg][PK]
            if (in_len < 2 + 2)
            {
                return ERR_FAIL;
            }
            siglen = get_u16_from_buf(dat_in + offset);
            offset += 2;
            p_sig = dat_in + offset;
            offset += siglen;
            msglen = get_u16_from_buf(dat_in + offset);
            offset += 2;
            p_msg = dat_in + offset;
            offset += msglen;
            if ((offset + SQISIGN_PK_LEN) != in_len)
            {
                return ERR_FAIL;
            }
            p_pk = dat_in + offset;
            {
                uint8_t *sm = dat_out;
                unsigned long long smlen = siglen + msglen;
                unsigned long long out_mlen;
                memcpy(sm, p_sig, siglen);
                memcpy(sm + siglen, p_msg, msglen);
                if (crypto_sign_open(dat_out, &out_mlen, sm, smlen, p_pk))
                {
                    return ERR_FAIL;
                }
            }
            break;

        default:
            return ERR_FAIL;
    }
    return ERR_SUCCESS;
}
/************************ ALG 0x09 : LMS/HSS ************************/
#elif ENABLE_ALG_LMSHSS
#include "hss.h"
#include "hss_verify.h"
#define ALG_ID 0x09

/**
 * @brief LMS/HSS算法业务处理
 * CMD00: 生成密钥对
 * CMD01: 签名生成
 * CMD02: 签名验证
 * @param cmd 命令字
 * @param dat_in 输入数据缓冲区
 * @param in_len 输入数据长度
 * @param dat_out 输出数据缓冲区
 * @param out_len 输出数据长度（输出参数）
 * @return 执行结果：ERR_SUCCESS/ERR_FAIL
 */
static bool lmshss_update_private_key(unsigned char *private_key, size_t len_private_key, void *context) {
    (void)context;
    if (len_private_key <= 64) {
        memcpy(context, private_key, len_private_key);
    }
    return true;
}

static int lmshss_proc(uint8_t cmd, uint8_t *dat_in, uint16_t in_len, uint8_t *dat_out, uint16_t *out_len)
{
    uint16_t off = 0, msglen, siglen;
    uint8_t levels = 1;
    param_set_t lm_type = 0, lm_ots_type = 0;
    struct hss_extra_info info;
    *out_len = 0;
    memset(&info, 0, sizeof(info));
    
    switch (cmd)
    {
        case 0x00:
            // 生成密钥对 [层级+配置参数]
            if (in_len >= 1) {
                levels = dat_in[0];
            }
            *out_len = 96;  // PK(32) + SK(64)
            if (!hss_generate_private_key(NULL, levels, &lm_type, &lm_ots_type, 
                    lmshss_update_private_key, dat_out + 32, 
                    dat_out, 32, NULL, 0, &info))
            {
                return ERR_FAIL;
            }
            break;

        case 0x01:
            // 签名生成 [1B层级][2B消息长度][消息][SK]
            off = 0;
            if (in_len >= 1) {
                levels = dat_in[off];
            }
            off++;
            if (off + 2 > in_len) {
                return ERR_FAIL;
            }
            msglen = get_u16_from_buf(dat_in + off);
            off += 2;
            if (off + msglen > in_len) {
                return ERR_FAIL;
            }
            siglen = 1024;
            if (!hss_generate_signature(NULL, lmshss_update_private_key, dat_out + siglen,
                    dat_in + off, msglen, dat_out, siglen, &info))
            {
                return ERR_FAIL;
            }
            *out_len = siglen;
            break;

        case 0x02:
            // 签名验证 [1B层级][2B消息长度][消息][2B签名长度][签名][PK]
            off = 0;
            if (in_len >= 1) {
                levels = dat_in[off];
            }
            off++;
            if (off + 2 > in_len) {
                return ERR_FAIL;
            }
            msglen = get_u16_from_buf(dat_in + off);
            off += 2;
            if (off + msglen + 2 > in_len) {
                return ERR_FAIL;
            }
            siglen = get_u16_from_buf(dat_in + off + msglen);
            off += msglen + 2;
            if (off + siglen > in_len) {
                return ERR_FAIL;
            }
            if (!hss_validate_signature(dat_in + off + siglen, dat_in + 1, msglen,
                    dat_in + off, siglen, &info))
            {
                return ERR_FAIL;
            }
            break;

        default:
            return ERR_FAIL;
    }
    return ERR_SUCCESS;
}

#endif  // 算法选择条件编译结束

/****************************************************************************
 * 帧解析与响应处理
 * 协议格式：
 * 请求帧: [0xA5][ALG][CMD][LEN(小端2B)][DATA][XOR]
 * 响应帧: [0xA5][ALG][CMD][LEN(小端2B)][状态码+数据][XOR]
 ***************************************************************************/

/**
 * @brief 帧解析主函数
 * 帧格式：[HEAD(1B)][ALG_ID(1B)][CMD(1B)][LEN(2B)][DATA(NB)][XOR(1B)]
 * @return 执行结果：ERR_SUCCESS/ERR_FAIL
 */
int UART_FrameParse(void)
{
    uint8_t head = uart_rx_buf[0];
    uint8_t alg_id = uart_rx_buf[1];
    uint8_t cmd = uart_rx_buf[2];
    uint16_t dat_len = get_u16_from_buf(&uart_rx_buf[3]);
    uint8_t *dat_in = uart_rx_buf + 5;
    uint8_t xor_recv = uart_rx_buf[5 + dat_len];
    
    // 重置接收索引，准备接收下一帧
    rx_idx = 0;
    
    // 帧头校验
    if (head != FRAME_HEAD)
    {
    	UART_SendData((unsigned char *)"FRAME_HEAD ERR!",15);
        return ERR_FAIL;
    }
    
    // ALG_ID校验
    if (alg_id != ALG_ID)
    {
    	UART_SendData((unsigned char *)"ALG_ID ERR!",11);
        return ERR_FAIL;
    }
    
    // XOR校验
    uint8_t xor_calc = calc_xor(uart_rx_buf, 5 + dat_len);
    if (xor_calc != xor_recv)
    {
    	UART_SendData((unsigned char *)"CHECK_SUM ERR!",14);
        return ERR_FAIL;
    }
    
    // 业务处理
    size_t out_len = 0;
    uint8_t *dat_out = uart_tx_buf + 6;  // 业务数据从uart_tx_buf[6]开始（跳过头部5B和状态码1B）
    
#if ENABLE_ALG_MLKEM
    int ret = mlkem_proc(cmd, dat_in, dat_len, dat_out, &out_len);
#elif ENABLE_ALG_FRODOKEM
    int ret = frodokem_proc(cmd, dat_in, dat_len, dat_out, &out_len);
#elif ENABLE_ALG_POLARLAC
    int ret = polarlac_proc(cmd, dat_in, dat_len, dat_out, &out_len);
#elif ENABLE_ALG_DAWN
    int ret = dawn_proc(cmd, dat_in, dat_len, dat_out, &out_len);
#elif ENABLE_ALG_SCLOUDPLUS
    int ret = scloudplus_proc(cmd, dat_in, dat_len, dat_out, &out_len);
#elif ENABLE_ALG_HQC
    int ret = hqc_proc(cmd, dat_in, dat_len, dat_out, &out_len);
#elif ENABLE_ALG_MLDSA
    int ret = mldsa_proc(cmd, dat_in, dat_len, dat_out, &out_len);
#elif ENABLE_ALG_SPHINCS
    int ret = sphincs_proc(cmd, dat_in, dat_len, dat_out, &out_len);
#elif ENABLE_ALG_SQISIGN
    int ret = sqisign_proc(cmd, dat_in, dat_len, dat_out, &out_len);
#elif ENABLE_ALG_LMSHSS
    int ret = lmshss_proc(cmd, dat_in, dat_len, dat_out, &out_len);
#endif
    
    // 组装响应帧
    uart_tx_buf[0] = FRAME_HEAD;
    uart_tx_buf[1] = ALG_ID;
    uart_tx_buf[2] = cmd;
    
    // 响应数据格式: [状态码(1B)][业务数据]
    uart_tx_buf[5] = (ret == ERR_SUCCESS) ? ERR_SUCCESS : ERR_FAIL;  // 状态码
    
    // 业务数据已在uart_tx_buf[6..]存储，只需计算总长度
    if (out_len > 0 && ret == ERR_SUCCESS) {
        out_len += 1;  // 加上状态码长度
    } else {
        out_len = 1;   // 只有状态码
    }
    
    store_u16_to_buf(out_len, &uart_tx_buf[3]);
    uart_tx_buf[5 + out_len] = calc_xor(uart_tx_buf, 5 + out_len);
    
    // 发送响应
    UART_SendData(uart_tx_buf, 5 + out_len + 1);

    return (ret == ERR_SUCCESS) ? ERR_SUCCESS : ERR_FAIL;
}


int UART_GetOneByte(void)
{

	//UART_RcvData(&(uart_rx_buf[rx_idx]), 1);
	//rx_idx++;
	return 1;
}
/**
 * @brief UART数据接收处理
 * 循环读取串口数据，当帧完整时调用帧解析
 */
void UART_Process(void)
{
    uint8_t ch;

    UART_Init(9600);
    UART_SendData((unsigned char *)"Uart is ok!", 11);

    while (1)
    {
        ch = UART_RcvChar();

        /* 帧头位置收到非 0xA5 字节：这不是一帧的开头，直接丢弃。
           不加这一条，垃圾字节会被当成帧头累积进 buffer。 */
        if (rx_idx == 0 && ch != FRAME_HEAD)
        {
            continue;
        }

        uart_rx_buf[rx_idx++] = ch;

        /* 头部 5 字节（HEAD/ALG/CMD/LEN）到齐后才能算出整帧长度 */
        if (rx_idx >= FRAME_MIN_LEN)
        {
            uint16_t dat_len  = get_u16_from_buf(&uart_rx_buf[3]);
            uint16_t full_len = (uint16_t)(FRAME_HEAD_LEN + dat_len + 1);

            /* LEN 字段最多 65535，缓冲区只有 UART_RX_BUF_LEN，
               长度本身就不可能成立的帧直接丢弃，否则下面会越界写 */
            if (full_len > UART_RX_BUF_LEN)
            {
                rx_idx = 0;
                continue;
            }

            if (rx_idx == full_len)
            {
                UART_FrameParse();          /* 内部已把 rx_idx 清 0 */
            }
            else if (rx_idx > full_len)
            {
                rx_idx = 0;                 /* 失步：整帧丢弃，重新找帧头 */
            }
        }
    }
}
