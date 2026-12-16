/* Shared offline input for patchdiff and zdecode. The runtime image adapter
 * reads dyld mappings; these tests read thin x86-64 files without loading them. */
#ifndef AVXEMU_TEST_CORPUS_H
#define AVXEMU_TEST_CORPUS_H
#include <mach-o/loader.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *bytes;
    size_t size;
    const struct section_64 **sections;
    size_t nsections;
    int renamed;
    uint64_t *starts;
    size_t nstarts;
} corpus;

static int read_corpus(const char *path, corpus *c) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return 0; }
    long size = fseek(f, 0, SEEK_END) ? -1 : ftell(f);
    rewind(f);
    int ok = size >= (long)sizeof(struct mach_header_64) &&
             (c->bytes = malloc(size)) && fread(c->bytes, 1, size, f) == (size_t)size;
    fclose(f);
    if (!ok) return 0;
    c->size = size;
    const struct mach_header_64 *h = (const void *)c->bytes;
    if (h->magic != MH_MAGIC_64 || h->cputype != CPU_TYPE_X86_64 ||
        h->sizeofcmds > c->size - sizeof *h) return 0;
    c->sections = calloc(h->sizeofcmds / sizeof(struct section_64), sizeof *c->sections);
    if (!c->sections) return 0;
    const struct linkedit_data_command *fs = NULL;
    uint64_t base = UINT64_MAX;
    size_t pos = sizeof *h, limit = pos + h->sizeofcmds;
    for (uint32_t i = 0; i < h->ncmds; i++) {
        if (limit - pos < sizeof(struct load_command)) return 0;
        const struct load_command *lc = (const void *)(c->bytes + pos);
        if (lc->cmdsize < sizeof *lc || lc->cmdsize > limit - pos || lc->cmdsize % 8) return 0;
        pos += lc->cmdsize;
        if (lc->cmd == LC_FUNCTION_STARTS) {
            if (fs || lc->cmdsize < sizeof *fs) return 0;
            fs = (const void *)lc;
        }
        if (lc->cmd != LC_SEGMENT_64) continue;
        const struct segment_command_64 *sg = (const void *)lc;
        if (lc->cmdsize < sizeof *sg ||
            sg->nsects > (lc->cmdsize - sizeof *sg) / sizeof(struct section_64)) return 0;
        if (!strncmp(sg->segname, "__TEXT", sizeof sg->segname)) base = sg->vmaddr;
        if (!(sg->initprot & VM_PROT_EXECUTE)) continue;
        struct section_64 *sec = (void *)(sg + 1);
        for (uint32_t j = 0; j < sg->nsects; j++, sec++) {
            if (strncmp(sec->sectname, "__text", sizeof sec->sectname) || !sec->size) continue;
            if (sec->offset > c->size || sec->size > c->size - sec->offset ||
                sec->size > UINT64_MAX - sec->addr) return 0;
            if (sec->addr < sg->vmaddr || sec->offset < sg->fileoff ||
                sec->offset - sg->fileoff != sec->addr - sg->vmaddr ||
                sec->size > sg->filesize || sec->offset - sg->fileoff > sg->filesize - sec->size ||
                sec->offset < limit) return 0;
            /* Only the private buffer changes. Mavericks otool -s matches the
             * section's stale name even when its enclosing segment differs. */
            if (strncmp(sec->segname, sg->segname, 16)) {
                memcpy(sec->segname, sg->segname, 16);
                c->renamed = 1;
            }
            c->sections[c->nsections++] = sec;
        }
    }
    if (pos != limit || !c->nsections || base == UINT64_MAX || !fs ||
        fs->dataoff > c->size || fs->datasize > c->size - fs->dataoff) return 0;

    /* LC_FUNCTION_STARTS deltas continue from __TEXT across segment boundaries.
     * A section's file offset is independent of its distance from that base. */
    c->starts = calloc((size_t)fs->datasize + 1, sizeof *c->starts);
    if (!c->starts) return 0;
    const uint8_t *p = c->bytes + fs->dataoff, *end = p + fs->datasize;
    while (p < end) {
        uint64_t delta = 0;
        for (unsigned shift = 0;; shift += 7) {
            if (p == end || (shift == 63 && *p > 1)) return 0;
            uint8_t b = *p++;
            delta |= (uint64_t)(b & 127) << shift;
            if (!(b & 128)) break;
        }
        if (!delta) break;
        if (delta > UINT64_MAX - base) return 0;
        base += delta;
        c->starts[c->nstarts++] = base;
    }
    c->starts[c->nstarts] = UINT64_MAX;
    return c->nstarts != 0;
}

static inline int corpus_function(const corpus *c, const struct section_64 *sec, size_t *i,
                                  size_t *start, size_t *end) {
    while (*i < c->nstarts && c->starts[*i] < sec->addr) ++*i;
    if (*i == c->nstarts || c->starts[*i] >= sec->addr + sec->size) return 0;
    *start = c->starts[*i] - sec->addr;
    ++*i;
    *end = c->starts[*i] - sec->addr;
    if (*end > sec->size) *end = sec->size;
    return 1;
}

static void free_corpus(corpus *c) {
    free(c->bytes);
    free(c->sections);
    free(c->starts);
}
#endif
