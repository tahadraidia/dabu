#ifndef DABU_LZ4_H
#define DABU_LZ4_H

#include <stddef.h>

int lz4_decompress(const uint8_t* src, uint8_t* dst, size_t size, size_t allocated, size_t cap);

#endif
