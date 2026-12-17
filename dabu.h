#ifndef _DABU_H
#define _DABU_H

#define DABU_MAX_NAME 1024

#include <stdint.h>
#include <stddef.h>

struct dabu_assembly {
    uint32_t    hash32;
    uint32_t    dummy;
    uint64_t    hash64;
    uint32_t    blob_id;
    uint32_t    blob_idx;
    char 	    name[DABU_MAX_NAME];
    size_t 	    size;
    uint8_t     *data; /* Decompresssed data. */
};

typedef struct dabu_assembly dabu_assembly;

enum dabu_err {
    DABU_OK = 0,
    DABU_ERR_INVALID_ARG,       /* NULL pointer or zero-length required input */
    DABU_ERR_TRUNCATED,         /* input shorter than a header/descriptor/payload claims */
    DABU_ERR_BAD_MAGIC,         /* not XABA */
    DABU_ERR_BAD_VERSION,
    DABU_ERR_BAD_ENTRY_COUNT,   /* zero, or more than input could possibly hold */
    DABU_ERR_BAD_DESCRIPTOR,    /* offset/size out of range or overlapping */
    DABU_ERR_BAD_PAYLOAD,       /* XALZ magic/size invalid */
    DABU_ERR_DECOMPRESS,        /* LZ4_decompress_safe failed */
    DABU_ERR_OOM,
    DABU_ERR_NOT_FOUND,         /* Item/object not found */

    DABU_ERR__COUNT             /* sentinel */
};
typedef enum dabu_err dabu_err;

struct dabu_ctx {
    dabu_assembly   *assemblies;
    size_t          count;
};

typedef struct dabu_ctx dabu_ctx;

dabu_err dabu_parse(dabu_ctx **, const uint8_t *, const size_t, const uint8_t *, const size_t);
dabu_err dabu_parse_blob(dabu_ctx **, const uint8_t *, const size_t);
dabu_err dabu_parse_manifest(dabu_ctx **, const size_t, const uint8_t *, const size_t);

size_t	 dabu_count(const dabu_ctx *);	
void     dabu_free(dabu_ctx **);
const dabu_assembly *dabu_get(const dabu_ctx *, size_t);

const char *dabu_strerror(const dabu_err);

#endif
