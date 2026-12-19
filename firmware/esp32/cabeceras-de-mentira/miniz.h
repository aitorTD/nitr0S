// Cabecera de mentira: lo justo para que comprobar-sintaxis.sh compile epub.c
// sin ESP-IDF. La de verdad la trae esp_rom, y tinfl_decompress vive en la ROM
// del ESP32-S3.
#ifndef FALSO_MINIZ_H
#define FALSO_MINIZ_H
#include <stddef.h>
#include <stdint.h>

#define TINFL_LZ_DICT_SIZE 32768
enum { TINFL_FLAG_PARSE_ZLIB_HEADER = 1, TINFL_FLAG_HAS_MORE_INPUT = 2 };
typedef enum {
    TINFL_STATUS_FAILED = -1,
    TINFL_STATUS_DONE = 0,
    TINFL_STATUS_NEEDS_MORE_INPUT = 1,
    TINFL_STATUS_HAS_MORE_OUTPUT = 2
} tinfl_status;
typedef struct { uint32_t relleno[2800]; } tinfl_decompressor;
#define tinfl_init(d) ((void)(d))
tinfl_status tinfl_decompress(tinfl_decompressor *r, const uint8_t *pIn_buf_next,
                              size_t *pIn_buf_size, uint8_t *pOut_buf_start,
                              uint8_t *pOut_buf_next, size_t *pOut_buf_size,
                              const uint32_t decomp_flags);
#endif
