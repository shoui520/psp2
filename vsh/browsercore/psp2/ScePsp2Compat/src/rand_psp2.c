#include <unistd.h>
#include <openssl/rand.h>

int RAND_poll(void)
{
    unsigned char buf[32];
    unsigned int val = 0;
    unsigned int i;

    for (i = 0; i < sizeof(buf); ++i) {
        if ((i & 3) == 0)
            val = (unsigned int)random();
        buf[i] = (unsigned char)val;
        val >>= 8;
    }

    RAND_add(buf, (int)sizeof(buf), (double)sizeof(buf));
    return 1;
}
