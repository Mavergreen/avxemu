/*
 * zdecode.c — cross-check the emulator's decoder (decode.c) against the length
 * decoder (lde.c) over lzcnt/tzcnt sites in accepted functions, in both
 * the original F3 form and the patched F0/lock form. For each site the emulator
 * must (a) recognise it as LZCNT/TZCNT, (b) agree on the length, and (c) give
 * the same answer for the patched byte. Covers the long memory/SIB/disp forms
 * that the otool-based bintest can't reach (otool can't decode lzcnt at all).
 */
#include "lde.h"
#include "decode.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "corpus.h"

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: %s bin\n", argv[0]); return 2; }
    corpus c = {0};
    if (!read_corpus(argv[1], &c)) {
        fprintf(stderr, "%s: expected a thin x86-64 Mach-O with function starts\n", argv[1]);
        free_corpus(&c);
        return 2;
    }
    size_t scanned = 0, rejected = 0;
    long total=0, op_mismatch=0, len_mismatch=0, patched_mismatch=0, lenhist[16]={0};
    for (size_t section = 0; section < c.nsections; section++) {
        const struct section_64 *sec = c.sections[section];
        size_t span = c.size - sec->offset;
        uint8_t *text = c.bytes + sec->offset;
        size_t i = 0, start, end;
        while (corpus_function(&c, sec, &i, &start, &end)) {
            size_t res[256];
            long rn = lde_scan_func(text, start, end, span, 0, res, 256);
            if (rn < 0) { rejected++; continue; }
            scanned++;
            for(long k=0;k<rn;k++){
                size_t off=res[k];
                int zk,o2; int llen=x86_len(text+off,text+end,&zk,&o2);
                if(llen<=0||!zk) continue;
                total++; if(llen<16) lenhist[llen]++;
                /* (1) emulator decoder on the original F3 bytes */
                decoded d; int dlen=decode(text+off,&d);
                int want = (zk==1)?BMI_LZCNT:BMI_TZCNT;
                if(!(d.is_bmi && d.op==want)){ if(op_mismatch<8) printf("  OP mismatch @+%zx: emu op=%d want=%d\n",off,d.op,want); op_mismatch++; }
                if(dlen!=llen){ if(len_mismatch<8) printf("  LEN mismatch @+%zx: emu=%d lde=%d\n",off,dlen,llen); len_mismatch++; }
                /* (2) emulator decoder on the patched F0 form */
                uint8_t tmp[16]={0}; int n = (llen<16)?llen:15; memcpy(tmp,text+off,n);
                if(o2>=0 && o2<n && tmp[o2]==0xF3) tmp[o2]=0xF0;
                decoded d2; int dlen2=decode(tmp,&d2);
                if(!(d2.is_bmi && d2.op==want && dlen2==llen)){
                    if(patched_mismatch<8) printf("  PATCHED mismatch @+%zx: op=%d len=%d (want op=%d len=%d)\n",off,d2.op,dlen2,want,llen);
                    patched_mismatch++;
                }
            }
        }
    }
    free_corpus(&c);
    printf("  functions scanned: %zu   rejected: %zu\n", scanned, rejected);
    printf("%s\n  sites: %ld  op_mismatch: %ld  len_mismatch: %ld  patched_mismatch: %ld\n",
           argv[1], total, op_mismatch, len_mismatch, patched_mismatch);
    printf("  length histogram:");
    for(int l=1;l<13;l++) if(lenhist[l]) printf(" %d:%ld",l,lenhist[l]);
    printf("\n  RESULT: %s\n", (scanned&&op_mismatch==0&&len_mismatch==0&&patched_mismatch==0)?"PASS":"FAIL");
    return (!scanned||op_mismatch||len_mismatch||patched_mismatch)?1:0;
}
