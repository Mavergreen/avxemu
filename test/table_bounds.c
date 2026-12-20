/* Legacy recursive descent resolves a jump table only where the image declares one. */
#include "lde.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* lea rax,[rip+13] (-> 20); jmp rax; lea rdi,[rsi-0x10]; tzcnt r8d,r8d; ret; int3;
 * then at 20 two 4-byte entries relative to 20: -11 (-> 9) and -8 (-> 12, the
 * last byte of the lea at 9), then a value no table entry would hold. */
static const uint8_t fn[] = {
    0x48, 0x8d, 0x05, 0x0d, 0x00, 0x00, 0x00,
    0xff, 0xe0,
    0x48, 0x8d, 0x7e, 0xf0,
    0xf3, 0x45, 0x0f, 0xbc, 0xc0,
    0xc3, 0xcc,
    0xf5, 0xff, 0xff, 0xff,
    0xf8, 0xff, 0xff, 0xff,
    0x00, 0x00, 0x00, 0x40,
};
enum { N = sizeof fn };

static void map(const uint8_t *data, uint8_t *code, uint8_t *tgt, int *indirect) {
    memset(code, 0, N); memset(tgt, 0, N); *indirect = -1;
    assert(lde_rd_map_tables(fn, 0, N, N, code, tgt, indirect, 0, data));
}

int main(void) {
    uint8_t data[N], code[N], tgt[N]; int indirect;

    /* Nothing declared: the lea's target is not a table, so the jmp stays unresolved
     * and none of the bytes after it become code. Reading it as a table once made
     * byte 12 an instruction start overlapping the lea at 9, and avxemu wrote a
     * trampoline over the lea's displacement (Claude Code 2.1.352). */
    memset(data, 0, N);
    map(data, code, tgt, &indirect);
    if (code[12] || code[9] || indirect != 1) {
        fprintf(stderr, "undeclared table was resolved: code[9]=%d code[12]=%d indirect=%d\n",
                code[9], code[12], indirect);
        return 1;
    }

    /* One declared 4-byte JUMP32 entry, then opaque data: only that entry is read. */
    memset(data, 0, N);
    data[20] = LDE_DATA_JUMP32_START;
    data[21] = data[22] = data[23] = LDE_DATA_JUMP32;
    for (int i = 24; i < N; i++) data[i] = LDE_DATA_OPAQUE;
    map(data, code, tgt, &indirect);
    if (!code[9] || !tgt[9] || !code[13] || code[12] || indirect != 0) {
        fprintf(stderr, "declared table misread: code[9]=%d tgt[9]=%d code[13]=%d code[12]=%d indirect=%d\n",
                code[9], tgt[9], code[13], code[12], indirect);
        return 1;
    }

    /* One declared span holding two tables back to back, as LC_DATA_IN_CODE merges
     * them: the jmp's table at 28 ends where the table another lea names begins (32),
     * so 32's entry is never read relative to 28 (which would make byte 12 code). */
    static const uint8_t merged[] = {
        0x48, 0x8d, 0x05, 0x15, 0x00, 0x00, 0x00,   /* lea rax,[rip+21] -> 28 */
        0xff, 0xe0,                                 /* jmp rax */
        0x48, 0x8d, 0x7e, 0xf0,                     /* lea rdi,[rsi-0x10] */
        0xf3, 0x45, 0x0f, 0xbc, 0xc0,               /* tzcnt r8d,r8d */
        0xc3,
        0x48, 0x8d, 0x0d, 0x06, 0x00, 0x00, 0x00,   /* lea rcx,[rip+6] -> 32 */
        0xc3, 0xcc,
        0xed, 0xff, 0xff, 0xff,                     /* 28: -19 -> 9 */
        0xf0, 0xff, 0xff, 0xff,                     /* 32: -16, 12 if read from 28 */
    };
    enum { M = sizeof merged };
    uint8_t mdata[M] = {0}, mcode[M] = {0}, mtgt[M] = {0};
    mdata[28] = LDE_DATA_JUMP32_START;
    for (int i = 29; i < M; i++) mdata[i] = LDE_DATA_JUMP32;
    indirect = -1;
    assert(lde_rd_map_tables(merged, 0, M, M, mcode, mtgt, &indirect, 0, mdata));
    /* For patch safety 32's entry still counts as a branch target, read from either base. */
    if (!mcode[9] || !mcode[13] || mcode[12] || !mtgt[12] || indirect != 0) {
        fprintf(stderr, "merged span misread: code[9]=%d code[13]=%d code[12]=%d indirect=%d\n",
                mcode[9], mcode[13], mcode[12], indirect);
        return 1;
    }
    /* A second indirect jmp with no lea of its own is not resolved by the first's table. */
    static uint8_t twice[M];
    memcpy(twice, merged, M);
    twice[18] = 0xff; twice[19] = 0xe1;           /* after tzcnt: jmp rcx, not ret */
    twice[20] = 0xcc; twice[21] = 0xcc; twice[22] = 0xcc; twice[23] = 0xcc; twice[24] = 0xcc; twice[25] = 0xcc;
    twice[26] = 0xcc;
    uint8_t tcode[M] = {0}, ttgt[M] = {0};
    indirect = -1;
    assert(lde_rd_map_tables(twice, 0, M, M, tcode, ttgt, &indirect, 0, mdata));
    if (indirect != 1) {
        fprintf(stderr, "jmp with no lea inherited an earlier table: indirect=%d\n", indirect);
        return 1;
    }
    puts("table-bounds: ok");
    return 0;
}
