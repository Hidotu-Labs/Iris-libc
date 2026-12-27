#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

int main(void)
{
    static Bytef input[131072], restored[sizeof input];
    for (size_t i = 0; i < sizeof input; ++i)
        input[i] = (Bytef)(i * 31 + i / 997);
    uLongf size = compressBound(sizeof input);
    Bytef *compressed = malloc(size);
    if (!compressed)
        return 1;
    if (compress2(compressed, &size, input, sizeof input, 6) != Z_OK)
        return 2;
    uLongf length = sizeof restored;
    if (uncompress(restored, &length, compressed, size) != Z_OK ||
        length != sizeof input || memcmp(input, restored, length))
        return 3;
    int ok = fwrite(compressed, 1, size, stdout) == size;
    free(compressed);
    return !ok;
}
