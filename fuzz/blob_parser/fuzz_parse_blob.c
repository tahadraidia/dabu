#include <stddef.h>
#include <stdint.h>
#include <assert.h>

#include "../dabu.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    dabu_ctx *ctx = NULL;
    dabu_err err = dabu_parse_blob(&ctx, data, size);

    if (err != DABU_OK)
    {
        assert(ctx == NULL);
        assert((unsigned)err < DABU_ERR__COUNT);
        return 0;
    }

    assert(ctx != NULL);

    size_t n = dabu_count(ctx);

    assert(dabu_get(ctx, n) == NULL);

    dabu_free(&ctx);
    assert(ctx == NULL);

    return 0;
}
