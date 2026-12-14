#include "huff_error.h"

const char *huff_status_str(HuffStatus status) {
    switch (status) {
    case HUFF_OK:
        return "Success";
    case HUFF_ERR_INVALID_ARG:
        return "Invalid argument";
    case HUFF_ERR_ALLOC:
        return "Memory allocation failed";
    case HUFF_ERR_IO_OPEN:
        return "Failed to open file";
    case HUFF_ERR_IO_READ:
        return "Failed while reading file";
    case HUFF_ERR_IO_WRITE:
        return "Failed while writing file";
    case HUFF_ERR_BAD_MAGIC:
        return "Invalid file signature (expected HUFF)";
    case HUFF_ERR_UNSUPPORTED_VERSION:
        return "Unsupported archive format version";
    case HUFF_ERR_CORRUPT_HEADER:
        return "Corrupted or truncated archive header";
    case HUFF_ERR_CORRUPT_STREAM:
        return "Corrupted or truncated compressed bitstream";
    default:
        return "Unknown error";
    }
}
