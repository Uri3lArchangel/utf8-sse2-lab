#include "utf8.h"
#include <stdio.h>
#include <string.h>

enum { ChunkSize = 16384 };

/* Withhold only a possible incomplete scalar, never a full four-byte scalar.
 * The SIMD validator still checks all bytes, including retained lead bytes,
 * on a later iteration or at EOF. */
static size_t complete_prefix(const uint8_t *buf, size_t n) {
    if (n == 0) return 0;
    size_t lead = n - 1;
    while (lead > 0 && n - lead < 4 && (buf[lead] & 0xc0) == 0x80)
        --lead;

    const uint8_t b = buf[lead];
    const size_t width = b >= 0xc2 && b <= 0xdf ? 2
                       : b >= 0xe0 && b <= 0xef ? 3
                       : b >= 0xf0 && b <= 0xf4 ? 4 : 1;
    return n - lead < width ? lead : n;
}

static int validate_file(FILE *fp) {
    uint8_t buf[ChunkSize + 3];
    size_t kept = 0;

    for (;;) {
        const size_t got = fread(buf + kept, 1, ChunkSize, fp);
        const size_t n = kept + got;
        if (ferror(fp)) { perror("read"); return 2; }
        const int at_end = feof(fp);
        const size_t prefix = at_end ? n : complete_prefix(buf, n);
        if (!utf8_sse2(buf, prefix)) return 1;
        if (at_end) return 0;
        kept = n - prefix;
        memmove(buf, buf + prefix, kept);
    }
}

int main(int argc, char **argv) {
    if (argc != 2) { fputs("usage: utf8check FILE|-\n", stderr); return 2; }
    const int from_stdin = strcmp(argv[1], "-") == 0;
    FILE *fp = from_stdin ? stdin : fopen(argv[1], "rb");
    if (!fp) { perror(argv[1]); return 2; }

    const int code = validate_file(fp);
    if (!from_stdin && fclose(fp) == EOF) { perror("close"); return 2; }
    if (code == 2) return code;
    if (puts(code == 0 ? "valid UTF-8" : "invalid UTF-8") == EOF ||
        fflush(stdout) == EOF) {
        perror("write");
        return 2;
    }
    return code;
}
