#ifndef DABU_LZ4_H
#define DABU_LZ4_H

int lz4_decompress(const uint8_t* src, uint8_t* dst, uint32_t size, uint32_t allocated, uint32_t cap);

#endif
