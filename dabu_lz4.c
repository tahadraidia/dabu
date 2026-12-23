#include <stdint.h>

#include "dabu_lz4.h"
#include "lib/lz4.h"

int
lz4_decompress(
    const uint8_t*  src,
    uint8_t*        dst,
    size_t          size,
    size_t          allocated,
    size_t          cap
)
{
    if (!src || !dst) return -1;

    if (size >= cap) return 0;

    return
        LZ4_decompress_safe(
            (const char*)src,
            (char*)dst,
            (int)size,
            (int)allocated
            );
}
