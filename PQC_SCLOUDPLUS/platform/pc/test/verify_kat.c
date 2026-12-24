#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "api.h"
#include "drng.h"
#include "operator_interface.h"

#define EXPECTED_RECORDS 10
#define SEED_LEN_BYTES   64u

static DRNG_ctx g_drng;

int OP_trng(void *buffer, int size)
{
    if (buffer == NULL || size < 0) {
        return OP_FAILURE;
    }
    if (size == 0) {
        return OP_SUCCESS;
    }
    return get_random_number(&g_drng, (unsigned char *)buffer,
                             (unsigned long long)size * 8ULL) == 0
               ? OP_SUCCESS
               : OP_FAILURE;
}

static int read_line_dynamic(FILE *f, char **out)
{
    size_t cap = 256u, len = 0u;
    char *line = (char *)malloc(cap);
    int ch;
    if (line == NULL) return -1;
    while ((ch = fgetc(f)) != EOF) {
        if (ch == '\n') break;
        if (len + 1u >= cap) {
            cap *= 2u;
            char *nl = (char *)realloc(line, cap);
            if (nl == NULL) { free(line); return -1; }
            line = nl;
        }
        line[len++] = (char)ch;
    }
    if (ferror(f) || (ch == EOF && len == 0u)) {
        free(line);
        return (ch == EOF && len == 0u && !ferror(f)) ? 0 : -1;
    }
    if (len > 0u && line[len - 1u] == '\r') len--;
    line[len] = '\0';
    *out = line;
    return 1;
}

static int read_nonempty(FILE *f, char **out)
{
    char *line = NULL;
    int rc;
    do {
        rc = read_line_dynamic(f, &line);
        if (rc <= 0) return rc;
        if (line[0] == '\0') { free(line); line = NULL; }
    } while (line == NULL);
    *out = line;
    return 1;
}

static int hex_val(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int read_hex(FILE *f, const char *prefix, uint8_t *buf, size_t len)
{
    char *line = NULL;
    size_t n = strlen(prefix);
    if (read_nonempty(f, &line) <= 0) return -1;
    if (strncmp(line, prefix, n) != 0 || strlen(line + n) != len * 2u) {
        free(line);
        return -1;
    }
    for (size_t i = 0; i < len; i++) {
        int hi = hex_val(line[n + 2u * i]);
        int lo = hex_val(line[n + 2u * i + 1u]);
        if (hi < 0 || lo < 0) { free(line); return -1; }
        buf[i] = (uint8_t)((hi << 4) | lo);
    }
    free(line);
    return 0;
}

static int check_len_line(FILE *f, const char *prefix, size_t expected)
{
    char *line = NULL;
    size_t n = strlen(prefix);
    if (read_nonempty(f, &line) <= 0) return -1;
    unsigned long long val = 0;
    int ok = (strncmp(line, prefix, n) == 0 && sscanf(line + n, "%llu", &val) == 1 && val == expected);
    free(line);
    return ok ? 0 : -1;
}

int main(int argc, char **argv)
{
    scloudplus_level_t level;
    if (argc != 3) {
        fprintf(stderr, "usage: %s <128|192|256> <kat_file>\n", argv[0]);
        return 2;
    }
    if (strcmp(argv[1], "128") == 0) level = SCLOUDPLUS_128;
    else if (strcmp(argv[1], "192") == 0) level = SCLOUDPLUS_192;
    else if (strcmp(argv[1], "256") == 0) level = SCLOUDPLUS_256;
    else { fprintf(stderr, "invalid level %s\n", argv[1]); return 2; }

    const scloudplus_params_t *p = SCLOUDPLUS_get_params(level);
    FILE *f = fopen(argv[2], "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", argv[2]); return 2; }

    uint8_t seed[SEED_LEN_BYTES];
    uint8_t *pk = (uint8_t *)malloc(p->publickeybytes);
    uint8_t *sk = (uint8_t *)malloc(p->secretkeybytes);
    uint8_t *ct = (uint8_t *)malloc(p->ciphertextbytes);
    uint8_t *ss = (uint8_t *)malloc(p->bytes);
    uint8_t *ss_dec = (uint8_t *)malloc(p->bytes);
    uint8_t *exp = (uint8_t *)malloc(p->secretkeybytes);
    int rc = 1;

    if (!pk || !sk || !ct || !ss || !ss_dec || !exp) goto out;

    for (int i = 0; i < EXPECTED_RECORDS; i++) {
        char *line = NULL;
        char expect_cnt[32];
        snprintf(expect_cnt, sizeof(expect_cnt), "Count = %d", i);
        if (read_nonempty(f, &line) <= 0 || strcmp(line, expect_cnt) != 0) {
            free(line);
            fprintf(stderr, "count mismatch at %d\n", i);
            goto out;
        }
        free(line);

        if (check_len_line(f, "Seed_Len = ", SEED_LEN_BYTES) != 0 ||
            read_hex(f, "Seed = ", seed, SEED_LEN_BYTES) != 0) {
            fprintf(stderr, "seed parse fail at %d\n", i);
            goto out;
        }
        if (init_random_number(&g_drng, seed, SEED_LEN_BYTES) != 0) goto out;
        if (crypto_kem_keypair(level, pk, sk) != 0) goto out;

        if (check_len_line(f, "PK_Len = ", p->publickeybytes) != 0 ||
            read_hex(f, "PK = ", exp, p->publickeybytes) != 0 ||
            memcmp(pk, exp, p->publickeybytes) != 0) {
            fprintf(stderr, "PK mismatch at count %d\n", i);
            goto out;
        }
        if (check_len_line(f, "SK_Len = ", p->secretkeybytes) != 0 ||
            read_hex(f, "SK = ", exp, p->secretkeybytes) != 0 ||
            memcmp(sk, exp, p->secretkeybytes) != 0) {
            fprintf(stderr, "SK mismatch at count %d\n", i);
            goto out;
        }

        if (crypto_kem_enc(level, ct, ss, pk) != 0) goto out;
        if (check_len_line(f, "CT_Len = ", p->ciphertextbytes) != 0 ||
            read_hex(f, "CT = ", exp, p->ciphertextbytes) != 0 ||
            memcmp(ct, exp, p->ciphertextbytes) != 0) {
            fprintf(stderr, "CT mismatch at count %d\n", i);
            goto out;
        }
        if (check_len_line(f, "SS_Len = ", p->bytes) != 0 ||
            read_hex(f, "SS = ", exp, p->bytes) != 0 ||
            memcmp(ss, exp, p->bytes) != 0) {
            fprintf(stderr, "SS mismatch at count %d\n", i);
            goto out;
        }
        if (crypto_kem_dec(level, ss_dec, ct, sk) != 0 ||
            memcmp(ss, ss_dec, p->bytes) != 0) {
            fprintf(stderr, "Decaps mismatch at count %d\n", i);
            goto out;
        }
    }

    printf("PASS KAT %s (%d/%d records exact match)\n", p->algname, EXPECTED_RECORDS, EXPECTED_RECORDS);
    rc = 0;

out:
    fclose(f);
    free(pk); free(sk); free(ct); free(ss); free(ss_dec); free(exp);
    return rc;
}
