/* Use the same executable sections for otool, patchdiff and zdecode. */
#include "corpus.h"
#include <inttypes.h>
#include <fcntl.h>

int main(int argc, char **argv) {
    corpus c = {0};
    if (argc != 3 || !read_corpus(argv[1], &c)) {
        fprintf(stderr, "expected a thin x86-64 Mach-O with function starts\n");
        free_corpus(&c);
        return 2;
    }
    for (size_t i = 0; i < c.nsections; i++) {
        const struct section_64 *s = c.sections[i];
        char name[17] = {0};
        memcpy(name, s->segname, 16);
        if (!*name || *name == '-' || strpbrk(name, " \t\r\n")) {
            free_corpus(&c);
            return 2;
        }
        printf("%s %016" PRIx64 " %u %016" PRIx64 "\n",
               name, s->addr, s->offset, s->addr + s->size);
    }
    if (c.renamed) {
        int fd = open(argv[2], O_WRONLY | O_CREAT | O_EXCL, 0600);
        FILE *f = fd < 0 ? NULL : fdopen(fd, "wb");
        if (!f || fwrite(c.bytes, 1, c.size, f) != c.size || fclose(f)) {
            perror(argv[2]);
            free_corpus(&c);
            return 2;
        }
    }
    free_corpus(&c);
    return 0;
}
