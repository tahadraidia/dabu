#include <stdint.h>

#include "dabu_lz4.h"
#include "lib/lz4.h"

int
lz4_decompress(
    const uint8_t* src,
    uint8_t* dst,
    uint32_t size,
    uint32_t allocated,
    uint32_t cap
)
{
    if (!src || !dst) return -1;

    if (size >= cap) return 0;

    return
        LZ4_decompress_safe(
            (const char*)src,
            (char*)dst,
            size,
            allocated
            );
}
