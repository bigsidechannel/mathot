#ifndef MT_RESOURCES_INTERNAL_H
#define MT_RESOURCES_INTERNAL_H
#include <mathot/resources.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool mt_is_ktx2(const uint8_t *bytes, size_t size);
MtResult mt_decode_ktx2(const uint8_t *bytes, size_t size, const char *path,
                        MtImage *out);
#endif
