#include "platform/darwin/image.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const avxemu_darwin_extent one[]={{0x100,0x30}};

static void single_range(void) {
    struct data_in_code_entry records[]={{0x110,8,4},{0x128,4,1}};
    avxemu_data_span spans[2],before[2]; size_t n=99;
    assert(avxemu_darwin_data_spans(records,sizeof records,0,one,1,0,0,spans,&n));
    assert(n==2 && spans[0].range==0 && spans[0].begin==16 && spans[0].end==24 && spans[1].end==44);
    memcpy(before,spans,sizeof spans);
    for(int mode=0;mode<8;mode++) {
        struct data_in_code_entry bad[2]; memcpy(bad,records,sizeof bad);
        size_t size=sizeof bad;
        if(mode==0) size--;
        if(mode==1) bad[0].offset=0xff;
        if(mode==2) bad[1].offset=0x12f;
        if(mode==3) bad[0].length=0;
        if(mode==4) bad[1].offset=0x114;
        if(mode==5) bad[0].kind=6;
        if(mode==6) bad[0].length=7;
        if(mode==7) bad[1].offset=0xffffffffu;
        n=99;
        assert(!avxemu_darwin_data_spans(bad,size,0,one,1,0,0,spans,&n));
        assert(n==99 && !memcmp(before,spans,sizeof spans));
    }
    assert(avxemu_darwin_data_spans(0,0,0,one,1,0,0,0,&n) && n==0);
}

/* Code split over several executable segments: each record lands in the
 * range that holds it, numbered as the ranges are. */
static void several_ranges(void) {
    const avxemu_darwin_extent two[]={{0x100,0x30},{0x400,0x20}};
    struct data_in_code_entry records[]={{0x110,8,4},{0x404,4,1}};
    avxemu_data_span spans[2]; size_t n=99;
    assert(avxemu_darwin_data_spans(records,sizeof records,0,two,2,0,0,spans,&n));
    assert(n==2 && spans[0].range==0 && spans[0].begin==16 && spans[0].end==24);
    assert(spans[1].range==1 && spans[1].begin==4 && spans[1].end==8);
    struct data_in_code_entry between[]={{0x200,4,1}}, across[]={{0x12c,8,1}};
    n=99;
    assert(!avxemu_darwin_data_spans(between,sizeof between,0,two,2,0,0,spans,&n) && n==99);
    assert(!avxemu_darwin_data_spans(across,sizeof across,0,two,2,0,0,spans,&n) && n==99);
}

/* A post-link trim (Bun's, in Claude Code 2.1.339) removes code from the file
 * and leaves a hole in the address space, but keeps the old records: an offset
 * is then base+offset in memory. Records wholly inside a hole describe code
 * that is gone and are dropped; any other record outside a range refuses. */
static void stale_records_over_a_hole(void) {
    const uint64_t base=0x100000000;
    const avxemu_darwin_extent ranges[]={{base+0x2dc0,0x40},{base+0x4d98000,0x100}};
    const avxemu_darwin_extent mapped[]={{base,0x4000},{base+0x4d98000,0x1000}};
    struct data_in_code_entry records[]={{0x2dd0,4,1},{0x10000,8,4},{0x4d98010,8,4}};
    avxemu_data_span spans[3]; size_t n=99;
    assert(avxemu_darwin_data_spans(records,sizeof records,base,ranges,2,mapped,2,spans,&n));
    assert(n==2 && spans[0].range==0 && spans[0].begin==0x10 && spans[1].range==1 && spans[1].begin==0x10);
    struct data_in_code_entry inside_mapped[]={{0x3000,4,1}}, into_hole[]={{0x3ffc,8,1}};
    n=99;
    assert(!avxemu_darwin_data_spans(inside_mapped,sizeof inside_mapped,base,ranges,2,mapped,2,spans,&n) && n==99);
    assert(!avxemu_darwin_data_spans(into_hole,sizeof into_hole,base,ranges,2,mapped,2,spans,&n) && n==99);
    /* Without the mapped extents, a hole is not known to be one. */
    assert(!avxemu_darwin_data_spans(records,sizeof records,base,ranges,2,0,0,spans,&n) && n==99);
}

int main(void) {
    single_range();
    several_ranges();
    stale_records_over_a_hole();
    puts("darwin-data-contract: bounded, malformed, overlap, several-range and hole checks OK");
    return 0;
}
