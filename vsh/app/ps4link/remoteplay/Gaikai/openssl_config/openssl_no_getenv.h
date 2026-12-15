#ifndef GAIKAI_OPENSSL_NO_GETENV_H
#define GAIKAI_OPENSSL_NO_GETENV_H

#include <stdlib.h>

#define getenv(x) ((char *)0)

#endif
