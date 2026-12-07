/* An executable whose code spans two executable segments: each segment's
 * __text is a range, function starts and LC_DATA_IN_CODE land in the range
 * that holds them. */
#include "image.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>

extern int split_probe(int);
extern void *split_table(void);
__attribute__((noinline)) static int probe(int x) { return x + 3; }

int main(void) {
    assert(probe(2) == 5 && split_probe(1) == 8 && split_table());
    assert(avxemu_image_init());
    const avxemu_image *image = avxemu_image_main();
    assert(image && image->nranges == 2);
    assert(image->ranges[0].vaddr < image->ranges[1].vaddr);
    uint32_t r = 9; size_t off;
    assert(avxemu_image_find(image, (uintptr_t)&probe, 1, &r, &off) && r == 0);
    assert(avxemu_image_find(image, (uintptr_t)&split_probe, 1, &r, &off) && r == 1 && off == 0);
    const avxemu_function *f = avxemu_image_function(image, (uintptr_t)&split_probe);
    assert(f && f->range == 1 && f->begin == 0);
    assert(avxemu_image_function(image, (uintptr_t)&probe)->range == 0);
    size_t in_split = 0;
    for (size_t i = 0; i < image->ndata; i++)
        if (image->data[i].range == 1) { in_split++; assert(image->data[i].end - image->data[i].begin == 8); }
#ifdef AVXEMU_TEST_NO_DATA_REGIONS
    assert(in_split == 0);
#else
    assert(in_split == 1);
#endif
    puts("image-split: OK");
    return 0;
}
