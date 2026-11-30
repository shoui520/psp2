OpenSSL 0.9.8k
==============

The devkit Communication Processor's boot loader (NBL, stage 2 of nbl.nui) links OpenSSL
0.9.8k's big-number and RSA code ("Big Number part of OpenSSL 0.9.8k 25 Mar 2009", "RSA part
of OpenSSL 0.9.8k 25 Mar 2009"), with which it checks signatures, and its AES, with which it
decrypts images: bn_lib, bn_ctx, bn_mont, bn_exp, bn_gcd, bn_add, bn_mul, bn_div, bn_word,
bn_mod, bn_shift, bn_sqr, bn_recp, bn_asm, rsa_lib, rsa_eng, rsa_eay, rsa_none, rsa_pk1,
aes_cbc, aes_core, mem, mem_clr and (emptied by Sony's patch) err. This tree is the pristine
upstream release, kept to the files a build reads.

Upstream: openssl.org's `source/old/0.9.x/openssl-0.9.8k.tar.gz` (sha256
7e7cd4f3974199b729e6e3a0af08bd4279fde0370a1120c1a3b351ab090c6101). Files unchanged.

Kept: the 24 sources above (`crypto/bn/*.c`, `crypto/rsa/*.c`, `crypto/aes/*.c`, `crypto/mem.c`,
`crypto/mem_clr.c`, `crypto/err/err.c`), the headers they read
(`e_os.h`, `e_os2.h`, `crypto/cryptlib.h`, `crypto.h`, `opensslv.h`, `ossl_typ.h`, `symhacks.h`,
`asn1/asn1.h`, `bio/bio.h`, `buffer/buffer.h`, `err/err.h`, `lhash/lhash.h`, `rand/rand.h`,
`stack/stack.h`, `stack/safestack.h`, `bn/bn.h`, `bn/bn_lcl.h`, `rsa/rsa.h`, `aes/aes.h`,
`aes/aes_locl.h`), and LICENSE.
Left out: every other file of the release, and the generated `opensslconf.h`.

Built by the NBL build (`cp/nbl/Makefile`): the release is copied to the build folder, Sony's
changes are applied (`cp/nbl/openssl-0.9.8k-nbl.patch`), and the files are compiled with the CP
kernel's flags; `cp/nbl/include` supplies NBL's `opensslconf.h` and the C library headers.

License: the OpenSSL and SSLeay licenses (`LICENSE`).
