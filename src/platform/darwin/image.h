/* Private Mach-O adapter for loader integration and legacy scanner consumers. */
#ifndef AVXEMU_DARWIN_IMAGE_H
#define AVXEMU_DARWIN_IMAGE_H
#include <stdint.h>
#include "../../image.h"
#include <mach-o/loader.h>
const struct mach_header_64 *avxemu_main_image(intptr_t *slide, const char **name);
const struct mach_header_64 *avxemu_darwin_self_image(void);
int avxemu_darwin_image_uuid(int self, uint8_t uuid[16], const char **path);
/* Bounded LC_DATA_IN_CODE normalization, also used by metadata contracts.
 * A record's key is key_base + its offset; ranges and mapped are extents in
 * that same coordinate. Each record lies wholly in one range (its span gets
 * that range's index) or, when mapped is given, wholly outside every mapped
 * extent (it describes code a post-link trim removed, and is dropped). Any
 * other record refuses the whole table. */
typedef struct { uint64_t begin, size; } avxemu_darwin_extent;
int avxemu_darwin_data_spans(const void *records, size_t size, uint64_t key_base,
                            const avxemu_darwin_extent *ranges, size_t nranges,
                            const avxemu_darwin_extent *mapped, size_t nmapped,
                            avxemu_data_span *out, size_t *count);
#endif
