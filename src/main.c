#include "huff_codec.h"
#include "huff_error.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *prog) {
    const char *name = (prog != NULL && prog[0] != '\0') ? prog : "huffc";
    fprintf(stderr,
            "Usage:\n"
            "  %s compress <input_path> <output_path>\n"
            "  %s decompress <input_path> <output_path>\n",
            name, name);
}

int main(int argc, char *argv[]) {
    if (argc != 4) {
        print_usage((argc > 0) ? argv[0] : "huffc");
        return EXIT_FAILURE;
    }

    const char *cmd = argv[1];
    const char *input_path = argv[2];
    const char *output_path = argv[3];
    HuffStats stats = {0U, 0U};

    if (strcmp(cmd, "compress") == 0) {
        HuffStatus st = huff_compress_file(input_path, output_path, &stats);
        if (st != HUFF_OK) {
            fprintf(stderr, "Error compressing '%s': %s\n", input_path,
                    huff_status_str(st));
            return EXIT_FAILURE;
        }

        double reduction = 0.0;
        if (stats.original_bytes > 0U) {
            reduction =
                (1.0 - ((double)stats.compressed_bytes / (double)stats.original_bytes)) *
                100.0;
        }

        printf("Compressed '%s' -> '%s'\n", input_path, output_path);
        printf("  Original bytes   : %" PRIu64 "\n", stats.original_bytes);
        printf("  Compressed bytes : %" PRIu64 "\n", stats.compressed_bytes);
        printf("  Reduction        : %.2f%%\n", reduction);
        return EXIT_SUCCESS;
    }

    if (strcmp(cmd, "decompress") == 0) {
        HuffStatus st = huff_decompress_file(input_path, output_path, &stats);
        if (st != HUFF_OK) {
            fprintf(stderr, "Error decompressing '%s': %s\n", input_path,
                    huff_status_str(st));
            return EXIT_FAILURE;
        }

        printf("Decompressed '%s' -> '%s'\n", input_path, output_path);
        printf("  Compressed bytes : %" PRIu64 "\n", stats.compressed_bytes);
        printf("  Restored bytes   : %" PRIu64 "\n", stats.original_bytes);
        return EXIT_SUCCESS;
    }

    fprintf(stderr, "Unknown subcommand '%s'.\n", cmd);
    print_usage(argv[0]);
    return EXIT_FAILURE;
}
