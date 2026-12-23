#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "../dabu.h"

struct File_Info {
    long    size;
    uint8_t *data;
};

typedef struct File_Info File_Info;

void
help(const char* prog)
{
    fprintf(stderr, "%s <blob file> <manifest file (optional)> dump (optional)\n", prog);
    exit(EXIT_FAILURE);
}

long
file_get_size(FILE *file)
{
    long size = 0;
    if (!file) return size;

    if (fseek(file, 0, SEEK_END) != 0)
        return size;

    size = ftell(file);

    rewind(file);

    return size;
}

uint8_t
*file_get_bytes(
    FILE    *file,
    size_t  size
)
{
    uint8_t *buffer = NULL;
    size_t  ret = 0;

    if (!file || !size) return buffer;

    buffer = malloc(size);

    if (!buffer)
    {
        fprintf(stderr, "failed allocating memory\n");
        return NULL;
    }

    ret = fread(buffer, 1, size, file);

    if (ret != size)
    {
        fprintf(stderr, "fread() failed\n");
        return NULL;
    }

    return buffer;
}

File_Info
file_get_content(FILE *file)
{
    long    size = 0;
    uint8_t *data = NULL;

    if (!file) goto DONE;

    size = file_get_size(file);

    if (!size) goto DONE;

    data = file_get_bytes(file, (size_t)size);

DONE:
    return (File_Info){ size, data };
}

int
main(
    int argc,
    char *argv[]
)
{
    const char *blob_path 		= NULL;
    const char *manifest_path	= NULL;
    FILE *blob_file 	= NULL;
    FILE *manifest_file = NULL;
	bool has_manifest	= 0;
	bool has_dump		= 0;
	size_t count		= 0;
    dabu_ctx *ctx 		= NULL;
    dabu_err err 		= DABU_OK;
    File_Info blob_info = {0}, manifest_info = {0};

	if (argc < 2 || argc > 4)
	{
		help(argv[0]);
		exit(EXIT_FAILURE);
	}

	blob_path		= argv[1];
	manifest_path	= argc >=3 ? argv[2] : NULL;
	has_manifest	= manifest_path != NULL;
	has_dump		= argc == 4 && strcmp(argv[3], "--unpack") == 0;


    blob_file = fopen(blob_path, "rb");

    if (!blob_file) return EXIT_FAILURE;

	if (has_manifest)
	{
    	manifest_file = fopen(manifest_path, "rb");
		if (!manifest_file)
			has_manifest = 0;
	}

    blob_info = file_get_content(blob_file);

    if (!blob_info.size || !blob_info.data) return EXIT_FAILURE;

	if (has_manifest)
	{
    	manifest_info = file_get_content(manifest_file);
	}

    err = dabu_parse(
            &ctx,
            blob_info.data,
            (size_t)blob_info.size,
            manifest_info.data,
            (size_t)manifest_info.size
            );

	if (err != DABU_OK)
	{
		fprintf(stderr,"error (%d): %s\n", err, dabu_strerror(err));
		goto EXIT;
	}

    count = ctx->count;

    for (
        size_t i = 0;
        i < count;
        i++
        )
    {
        fprintf(
            stdout,
            "%ld) hash32: 0x%x hash64: 0x%lx blob id: %03d blob index: %04d assembly name: %s data size: %ld\n",
            i,
            ctx->assemblies[i].hash32,
            ctx->assemblies[i].hash64,
            ctx->assemblies[i].blob_id,
            ctx->assemblies[i].blob_idx,
            has_manifest ? ctx->assemblies[i].name : "N/A",
            ctx->assemblies[i].size
        );

		/* Dump files. */
		if (has_dump)
		{
			FILE *f = fopen(ctx->assemblies[i].name, "wb");

			if (!f) continue;

			fwrite(
				ctx->assemblies[i].data,
				ctx->assemblies[i].size,
				ctx->assemblies[i].size,
				f
				);

			fclose(f);
		}
    }

EXIT:

	if (ctx)
		dabu_free(&ctx);

	if (blob_info.data)
	{
		free(blob_info.data);
		blob_info.data = NULL;
	}

	if (manifest_info.data)
	{
		free(manifest_info.data);
		manifest_info.data = NULL;
	}

	if (blob_file)
    	fclose(blob_file);

	if (manifest_file)
    	fclose(manifest_file);

    return EXIT_SUCCESS;
}
