#ifndef HUFF_ERROR_H
#define HUFF_ERROR_H

typedef enum {
    HUFF_OK = 0,
    HUFF_ERR_INVALID_ARG,
    HUFF_ERR_ALLOC,
    HUFF_ERR_IO_OPEN,
    HUFF_ERR_IO_READ,
    HUFF_ERR_IO_WRITE,
    HUFF_ERR_BAD_MAGIC,
    HUFF_ERR_UNSUPPORTED_VERSION,
    HUFF_ERR_CORRUPT_HEADER,
    HUFF_ERR_CORRUPT_STREAM
} HuffStatus;

const char *huff_status_str(HuffStatus status);

#endif /* HUFF_ERROR_H */
