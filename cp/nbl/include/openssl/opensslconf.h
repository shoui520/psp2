/*
 * opensslconf.h - NBL's configuration of OpenSSL 0.9.8k (bn, rsa): 32-bit words with a 64-bit
 * product (BN_LLONG), no ENGINE (struct rsa_st as stage 2 has it), no FILE functions, no locks
 * (one thread)
 */
#ifndef OPENSSL_NO_ENGINE
#define OPENSSL_NO_ENGINE
#endif
#ifndef OPENSSL_NO_FP_API
#define OPENSSL_NO_FP_API
#endif
#ifndef OPENSSL_NO_ASM
#define OPENSSL_NO_ASM
#endif
#ifndef OPENSSL_NO_LOCKING
#define OPENSSL_NO_LOCKING
#endif

#undef OPENSSL_UNISTD
#define OPENSSL_UNISTD <unistd.h>

#if defined(HEADER_BN_H) && !defined(CONFIG_HEADER_BN_H)
#define CONFIG_HEADER_BN_H
#define BN_LLONG
#undef SIXTY_FOUR_BIT_LONG
#undef SIXTY_FOUR_BIT
#define THIRTY_TWO_BIT
#undef SIXTEEN_BIT
#undef EIGHT_BIT
#endif
