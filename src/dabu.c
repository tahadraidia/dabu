#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <stdbool.h>

#include "dabu.h"
#include "dabu_lz4.h"

const uint8_t   XABA_MAGIC[]= {0x58, 0x41, 0x42, 0x41};
const size_t    XABA_MAGIC_SIZE = sizeof(XABA_MAGIC);

#if 0
    /* TODO: implement signature check. */
    #define XALZ_MAGIC 0x5a4c4158
#endif


#define DABU_MAX_ASSEMBLY_SIZE  (64u * 1024u * 1024u)   /* 64 MiB; largest real .NET assembly is a few MiB, so this should do. */

#pragma pack(push, 1)
struct Assembly_Header {
	uint32_t magic;
	uint32_t version;
	uint32_t entry_count;
	uint32_t global_entry_count;
	uint32_t store_id;
};
#pragma pack(pop)

typedef struct Assembly_Header Assembly_Header;
const size_t ASM_HEADER_SIZE = sizeof(Assembly_Header);

#pragma pack(push, 1)
struct Assembly_Descriptor {
	uint32_t data_offset;
	uint32_t data_size;
	uint32_t debug_data_offset;
	uint32_t debug_data_size;
	uint32_t config_data_offset;
	uint32_t config_data_size;
};
#pragma pack(pop)

typedef struct Assembly_Descriptor Assembly_Descriptor;

#pragma pack(push, 1)
struct Assembly_Hash {
	union {
		uint32_t hash32;
		uint64_t hash64;
	};
	uint32_t mapping_index;
	uint32_t local_store_index;
	uint32_t store_id;
};
#pragma pack(pop)

typedef struct Assembly_Hash Assembly_Hash;

#pragma pack(push, 1)
struct XALZ_Entry {
	uint32_t magic;
	uint32_t index;
	uint32_t size;
};
#pragma pack(pop)

typedef struct XALZ_Entry XALZ_Entry;
const size_t XALZ_HEADER_SIZE = sizeof(XALZ_Entry);

dabu_err
xalz_get(
	const uint8_t	*pool,
	size_t		    pool_size,
	size_t    	    offset,
	XALZ_Entry		*out
)
{

	if (!pool || !out)
		return DABU_ERR_INVALID_ARG;

	if (offset > pool_size || sizeof(*out) > pool_size - offset)
		return DABU_ERR_TRUNCATED;

	memcpy(
		out,
		pool + offset,
		sizeof(*out)
	);

	return DABU_OK;
}

dabu_err
descriptor_get(
	const uint8_t       *pool,
	size_t			    pool_size,
	size_t			    base,
	size_t 			    limit,
	size_t 			    index,
	Assembly_Descriptor	*out
)
{
	if (!pool || !out)
		return DABU_ERR_INVALID_ARG;

	if (index >= limit)
		return DABU_ERR_TRUNCATED;

	if (base > pool_size ||
		limit > (pool_size - base) / sizeof(*out))
	{
		return DABU_ERR_TRUNCATED;
	}

	size_t offset = base + index * sizeof(*out);

	memcpy(out, pool + offset, sizeof(*out));

	return DABU_OK;
}


dabu_err
hash_get(
	const uint8_t  	*pool,
	size_t 		    pool_size,
	size_t 		    base,
	size_t 		    limit,
	size_t 		    index,
	Assembly_Hash	*out
)
{
	if (!pool || !out)
		return DABU_ERR_INVALID_ARG;

	if (base > pool_size ||
		limit > (pool_size - base) / sizeof(*out))
	{
		return DABU_ERR_TRUNCATED;
	}

	for (
		size_t i = 0;
		i < limit;
		i++
	)
	{

		Assembly_Hash hash;

		memcpy(
			&hash,
			pool + base + i * sizeof(hash),
			sizeof(hash)
		);

		if (hash.mapping_index == index)
		{
			*out = hash;
			return DABU_OK;
		}
	}

	return DABU_ERR_NOT_FOUND;
}

void dabu_free(dabu_ctx **ctx)
{
	if (!ctx || !*ctx)
		return;

	dabu_ctx *c = *ctx;
	if (c->assemblies && c->count)
	{
		for(size_t i = 0; i < c->count; i++)
		{
			free(c->assemblies[i].data);
			c->assemblies[i].data = NULL;
		}

		free(c->assemblies);
		c->assemblies = NULL;
	}

	free(c);
	*ctx = NULL;
}

dabu_err
dabu_parse(
	dabu_ctx **ctx,
	const uint8_t *asm_bytes,
	const size_t  asm_bytes_count,
	const uint8_t *manifest_bytes, /* Optional */
	const size_t  manifest_bytes_count /* Optional */
)
{
	const uint8_t *mnf_b = NULL;
	const uint8_t *asm_b = NULL;
	bool is_mnf  	= 0; /* Track if manifest is provided. */
	size_t asm_c    = 0;
	size_t mnf_c	= 0;
	dabu_err err = DABU_OK;

	if (!ctx)
		return DABU_ERR_INVALID_ARG;

	*ctx = NULL;

	if (!asm_bytes || !asm_bytes_count)
		return DABU_ERR_INVALID_ARG;   /* Invalid Parameter. */

	if (manifest_bytes && manifest_bytes_count)
		is_mnf = true;

	asm_b = asm_bytes;
	asm_c = asm_bytes_count;
	mnf_b = manifest_bytes;
	mnf_c = manifest_bytes_count;

	err = dabu_parse_blob(ctx, asm_b, asm_c);

	if (err != DABU_OK)
		return err;


	if (is_mnf)
	{
        err = dabu_parse_manifest(ctx,mnf_b, mnf_c);
        if (err != DABU_OK)
            return err;
	}

	return DABU_OK;
}

dabu_err
dabu_parse_blob(
	dabu_ctx **ctx,
	const uint8_t *asm_bytes,
	const size_t  asm_bytes_count
)
{
	const uint8_t *asmb = NULL;
	Assembly_Header aheader = { 0 };
	size_t asmc     = 0;
	size_t entries  = 0;
	size_t gentries = 0;
	size_t i        = 0;
	size_t base   = ASM_HEADER_SIZE;
	dabu_err err	= DABU_OK;
	size_t remaining = 0;

	if (!ctx)
		return DABU_ERR_INVALID_ARG;

	*ctx = NULL;

	if (!asm_bytes || asm_bytes_count < ASM_HEADER_SIZE)
		return  DABU_ERR_TRUNCATED;   /* Invalid file. */

	asmb = asm_bytes;
	asmc = asm_bytes_count;

	if (memcmp(asmb, &XABA_MAGIC, XABA_MAGIC_SIZE) != 0)
		return DABU_ERR_BAD_MAGIC;   /* Invalid XABA Signature. */

	memcpy(&aheader, asmb, ASM_HEADER_SIZE);

	if (!aheader.entry_count)
		return DABU_ERR_BAD_ENTRY_COUNT;   /* Invalid Descriptor Count Value. */

	if (!aheader.global_entry_count)
		return DABU_ERR_BAD_ENTRY_COUNT;   /* Invalid Hashes Count Value. */

	entries  = aheader.entry_count;
	gentries = aheader.global_entry_count;

	remaining = asmc - ASM_HEADER_SIZE;

	if (entries > remaining / sizeof(Assembly_Descriptor))
		return DABU_ERR_BAD_ENTRY_COUNT;

	remaining -= entries * sizeof(Assembly_Descriptor);

	if (gentries > remaining / (2 * sizeof(Assembly_Hash)))
		return DABU_ERR_BAD_ENTRY_COUNT;

	size_t hash32_table = base + (entries * sizeof(Assembly_Descriptor));
	size_t hash64_table = hash32_table + (gentries * sizeof(Assembly_Hash));

	*ctx = malloc(sizeof(**ctx));

	if (!*ctx)
		return DABU_ERR_OOM;

	(*ctx)->assemblies = calloc(gentries, sizeof(*(*ctx)->assemblies));

	if (!(*ctx)->assemblies)
	{
		dabu_free(ctx);
		return DABU_ERR_OOM;
	}

	(*ctx)->count = gentries;

	/* Get hashes. */
	for (
		i = 0;
		i < gentries;
		i++
	)
	{
		Assembly_Hash hash32 = { 0 };
		Assembly_Hash hash64 = { 0 };
		Assembly_Descriptor dsc = { 0 };
		XALZ_Entry xalz = { 0 };
		dabu_assembly *assembly = &(*ctx)->assemblies[i];

		memcpy(
			&hash32,
			asmb + hash32_table + i * sizeof(hash32),
			sizeof(hash32)
		);

		err = hash_get(
			asmb,
			asmc,
			hash64_table,
			gentries,
			hash32.mapping_index,
			&hash64
		);

		if (err != DABU_OK)
		{
			dabu_free(ctx);
			return err;
		}

		err = descriptor_get(
			asmb,
			asmc,
			base,
			entries,
			hash32.local_store_index,
			&dsc
		);

		if (err != DABU_OK)
		{
			dabu_free(ctx);
			return err;
		}

		if (dsc.data_offset > asmc || dsc.data_size > asmc - dsc.data_offset)
		{
			dabu_free(ctx);
    		return DABU_ERR_TRUNCATED;
		}

		if (dsc.data_size < XALZ_HEADER_SIZE)
		{
			dabu_free(ctx);
    		return DABU_ERR_BAD_DESCRIPTOR;
		}

		const uint8_t *comp = asmb + dsc.data_offset + XALZ_HEADER_SIZE;
		size_t comp_len = dsc.data_size - XALZ_HEADER_SIZE;

		err = xalz_get(
			asmb,
			asmc,
			dsc.data_offset,
			&xalz
		);

		if (err != DABU_OK)
		{
			dabu_free(ctx);
			return err;
		}

		/* TODO check XALZ signature. */

		assembly->size =  xalz.size;

		if (!assembly->size || assembly->size > DABU_MAX_ASSEMBLY_SIZE)
		{
			dabu_free(ctx);
			return DABU_ERR_BAD_PAYLOAD;
		}

		assembly->data = malloc(assembly->size);

		if (!assembly->data)
		{
			dabu_free(ctx);
			return DABU_ERR_OOM;
		}

		int r = lz4_decompress(
			comp,
			assembly->data,
			comp_len,
			assembly->size,
			asmc);

		if (r < 0 || (size_t)r != assembly->size)
		{
			dabu_free(ctx);
			return DABU_ERR_DECOMPRESS; /* LZ4 decompression failed. */
		}

		assembly->hash32 = hash32.hash32;
		assembly->hash64 = hash64.hash64;
		assembly->blob_id = hash64.store_id;
		assembly->blob_idx = hash64.local_store_index;

	}

	return DABU_OK;
}

#define DABU_MANIFEST_HASH32_OFFSET     0
#define DABU_MANIFEST_HASH64_OFFSET     12
#define DABU_MANIFEST_BLOBID_OFFSET     32
#define DABU_MANIFEST_BLOBIDX_OFFSET    41
#define DABU_MANIFEST_NAME_OFFSET       51
#define DABU_MANIFEST_HEADER_LENGTH     55  /* In Bytes. */


dabu_err
dabu_parse_manifest(
	dabu_ctx **ctx, 		/* Name field gets updated. */
	const uint8_t *bytes,	/* Actual manifest bytes. */
	const size_t count		/* Number of bytes of the manifest file. */
)
{
	if (!ctx || !(*ctx))
		return DABU_ERR_INVALID_ARG;

	if (!bytes || count < DABU_MANIFEST_HEADER_LENGTH)
		return DABU_ERR_TRUNCATED;

	/* Validate known manifest header fields. */
	if (
		bytes[DABU_MANIFEST_HASH32_OFFSET]  != 'H' ||
		bytes[DABU_MANIFEST_HASH64_OFFSET]  != 'H' ||
		bytes[DABU_MANIFEST_BLOBID_OFFSET]  != 'B' ||
		bytes[DABU_MANIFEST_BLOBIDX_OFFSET] != 'B' ||
		bytes[DABU_MANIFEST_NAME_OFFSET]    != 'N'
	)
	{
		return DABU_ERR_BAD_MAGIC;
	}


    const size_t c = (*ctx)->count;
    size_t index = 0;

    for (; index < c; index++)
    {
	    const uint8_t *line = bytes + DABU_MANIFEST_HEADER_LENGTH;
	    const uint8_t *end = bytes + count;

        while (line < end)
        {
            const uint8_t *next_line =
                memchr(line, '\n', (size_t)(end - line));

            const uint8_t *line_end = next_line ? next_line : end;

            size_t length = (size_t)(line_end - line);

            /* Strip Windows carriage return. */
            if (length > 0 && line[length - 1] == '\r')
                --length;

            char buffer[4224];

            /* Skip empty, oversized or invalid lines. */
            if (length > 0 &&
                length < sizeof(buffer) &&
                !memchr(line, '\0', length))
            {
                memcpy(buffer, line, length);
                buffer[length] = '\0';


                uint32_t hash32 = 0;
                uint64_t hash64 = 0;
                uint32_t blob_id = 0;
                uint32_t blob_idx = 0;
                char filename[4096] = {0};

                if (sscanf(
                        buffer,
                        "0x%" SCNx32 " 0x%" SCNx64
                        " %" SCNu32 " %" SCNu32 " %4095s",
                        &hash32,
                        &hash64,
                        &blob_id,
                        &blob_idx,
                        filename
                ) == 5)
                {
                    if ((*ctx)->assemblies[index].hash32 == hash32)
                    {
                        size_t name_length = strlen(filename);

                        if (name_length >= DABU_MAX_NAME)
                            name_length = DABU_MAX_NAME - 1;

                        memcpy(
                            (*ctx)->assemblies[index].name,
                            filename,
                            name_length
                        );

                        (*ctx)->assemblies[index]
                            .name[name_length] = '\0';
                    }
                }

            }

            line = next_line ? next_line + 1 : end;
        }
    }

	return (index == (*ctx)->count) ? DABU_OK : DABU_ERR_NOT_FOUND;
}

const char *
dabu_strerror(dabu_err err)
{
	static const char *const table[DABU_ERR__COUNT] = {
		[DABU_OK]                  = "success",
		[DABU_ERR_INVALID_ARG]     = "invalid argument",
		[DABU_ERR_TRUNCATED]       = "input truncated: shorter than header/descriptor/payload claims",
		[DABU_ERR_BAD_MAGIC]       = "bad magic: not an XABA assembly store",
		[DABU_ERR_BAD_VERSION]     = "unsupported assembly store version",
		[DABU_ERR_BAD_ENTRY_COUNT] = "invalid entry count",
		[DABU_ERR_BAD_DESCRIPTOR]  = "invalid descriptor: offset/size out of range or overlapping",
		[DABU_ERR_BAD_PAYLOAD]     = "invalid payload: bad XALZ magic or size",
		[DABU_ERR_DECOMPRESS]      = "LZ4 decompression failed",
		[DABU_ERR_OOM]             = "out of memory",
		[DABU_ERR_NOT_FOUND]       = "not found",
	};

	_Static_assert(sizeof table / sizeof table[0] == DABU_ERR__COUNT,
		"dabu_strerror table out of sync with enum dabu_err");

	if ((unsigned)err >= DABU_ERR__COUNT || table[err] == NULL)
		return "unknown error";

	return table[err];
}

size_t
dabu_count(const dabu_ctx *ctx)
{
	return ctx ? ctx->count : 0;
}

const dabu_assembly
*dabu_get(const dabu_ctx *ctx, size_t index)
{
	if (!ctx || !ctx->assemblies || index >= ctx->count)
        return NULL;
	return &ctx->assemblies[index];
}

