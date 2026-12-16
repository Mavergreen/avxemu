/*
 * patchdiff.c — prove the in-memory patcher is byte-exact and safe.
 *
 * Runs the SAME scan/patch logic the dylib uses (lde_scan_func, patch=1) over a
 * copy of the binary's __text, then diffs the patched copy against the original.
 * Asserts that EVERY differing byte is F3->F0 and sits at a real lzcnt/tzcnt the
 * decoder agrees on — i.e. the patcher never touches an unrelated byte. Any
 * other kind of diff (count, value, location) is a hard failure.
 */
#include "lde.h"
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
    long found = 0, diffs = 0, bad = 0, not_zcnt = 0;
    uint8_t *copy = malloc(c.size);
    if (!copy) { free_corpus(&c); return 2; }
    memcpy(copy, c.bytes, c.size);
    for (size_t section = 0; section < c.nsections; section++) {
        const struct section_64 *sec = c.sections[section];
        size_t span = c.size - sec->offset;
        uint8_t *text = copy + sec->offset;
        size_t i = 0, start, end;
        while (corpus_function(&c, sec, &i, &start, &end)) {
            size_t res[256];
            long rn = lde_scan_func(text, start, end, span, 1, res, 256);
            if (rn < 0) { rejected++; continue; }
            scanned++;
            found += rn;
        }
        uint8_t *orig = c.bytes + sec->offset;
        for(size_t k=0;k<sec->size;k++){
            if(text[k]==orig[k]) continue;
            diffs++;
            if(!(orig[k]==0xF3 && text[k]==0xF0)){
                if(bad<10) printf("  BAD DIFF at +%zu: %02x -> %02x (not F3->F0)\n",k,orig[k],text[k]);
                bad++; continue;
            }
            /* the F3 we flipped must begin a real lzcnt/tzcnt in the ORIGINAL bytes */
            int zk,o2; int len=x86_len(orig+k, orig+sec->size, &zk, &o2);
            if(!(len>0 && zk && o2==0)){ if(not_zcnt<10) printf("  DIFF at +%zu not a zcnt start (zk=%d o2=%d len=%d)\n",k,zk,o2,len); not_zcnt++; }
        }
    }
    free(copy);
    free_corpus(&c);
    printf("  functions scanned: %zu   rejected: %zu\n", scanned, rejected);
    printf("%s\n", argv[1]);
    printf("  found(patched): %ld   diffs: %ld   non-F3F0: %ld   non-zcnt: %ld\n",
           found, diffs, bad, not_zcnt);
    int okfail = scanned && (diffs==found) && (bad==0) && (not_zcnt==0);
    printf("  RESULT: %s (diffs==found:%d, all F3->F0:%d, all real zcnt:%d)\n",
           okfail?"PASS":"FAIL", diffs==found, bad==0, not_zcnt==0);
    return okfail?0:1;
}
