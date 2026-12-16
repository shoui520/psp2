#include <stddef.h>
#include <unistd.h>

size_t strlcpy(char *dst, const char *src, size_t size)
{
    const char *s = src;
    size_t n = size;

    if (!dst || !src)
        return 0;

    if (n > 1) {
        for (;;) {
            char c = *s++;
            *dst++ = c;
            --n;
            if (c == '\0') {
                --s;
                break;
            }
            if (n <= 1)
                break;
        }
    }

    if (n == 1)
        *dst = '\0';

    while (*s++ != '\0') {
    }

    return (size_t)(s - src - 1);
}

size_t strlcat(char *dst, const char *src, size_t size)
{
    char *d = dst;
    const char *s = src;
    size_t n = size;
    size_t dlen;

    if (!dst || !src)
        return 0;

    while (n != 0 && *d != '\0') {
        --n;
        ++d;
    }
    dlen = (size_t)(d - dst);

    if (n > 1) {
        for (;;) {
            char c = *s++;
            *d++ = c;
            --n;
            if (c == '\0') {
                --s;
                break;
            }
            if (n <= 1)
                break;
        }
    }

    if (n == 1)
        *d = '\0';

    while (*s++ != '\0') {
    }

    return dlen + (size_t)(s - src - 1);
}
