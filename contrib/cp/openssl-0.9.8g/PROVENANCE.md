OpenSSL 0.9.8g
==============

The devkit Communication Processor carries OpenSSL 0.9.8g twice: as the root file system's
libcrypto and libssl ("part of OpenSSL 0.9.8g 19 Oct 2007" in fsimage0.trf), and as the AES
of the SDM driver (sdmdrv.ko: AES_set_encrypt_key(), AES_set_decrypt_key(), AES_encrypt(),
AES_decrypt() and AES_cbc_encrypt(), which encrypt the SDM registry). This tree is the
pristine upstream release, kept to the files a build reads.

Upstream: openssl.org's `openssl-0.9.8g.tar.gz` (sha256
0e26886845de95716c9f1b9b75c0e06e9d4075d2bdc9e11504eaa5f7ee901cf0). Files unchanged.

Kept: `crypto/aes/aes.h`, `aes_locl.h`, `aes_core.c` and `aes_cbc.c`, `e_os2.h` (aes.h's
include), the headers Sony's cuiutil program reads (`crypto/crypto.h`, `opensslconf.h`,
`opensslv.h`, `ossl_typ.h`, `symhacks.h`, `asn1/asn1.h`, `bio/bio.h`, `bn/bn.h`, `rsa/rsa.h`,
`sha/sha.h`, `stack/stack.h`, `stack/safestack.h`), and LICENSE. Left out: every other file of
the release.

Built by the SDM driver's build (`cp/build/secure/linux/5_0_GROVER/drivers26/snsc/sdm/sdmdrv`,
its Makefile): aes_core.c and aes_cbc.c are copied into the driver's folder and compiled
there with the kernel's flags; include/ of the driver supplies the C library headers they
include and an empty opensslconf.h. Every function compiles to the original's bytes with
Sony CE Linux's GCC.

The programs' build (`cp/Makefile`, `programs`) copies the headers into one `openssl/` folder,
as OpenSSL's own build installs them, for cuiutil (`cp/confidential/sony/bin/cuiutil`).

License: the OpenSSL and SSLeay licenses (`LICENSE`).
