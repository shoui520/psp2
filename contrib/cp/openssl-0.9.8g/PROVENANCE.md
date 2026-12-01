OpenSSL 0.9.8g
==============

The devkit Communication Processor carries OpenSSL 0.9.8g twice: as the root file system's
libcrypto and libssl ("part of OpenSSL 0.9.8g 19 Oct 2007" in fsimage0.trf), and as the AES
of the SDM driver (sdmdrv.ko: AES_set_encrypt_key(), AES_set_decrypt_key(), AES_encrypt(),
AES_decrypt() and AES_cbc_encrypt(), which encrypt the SDM registry). This tree is the
pristine upstream release, kept to the files a build reads.

Upstream: openssl.org's `openssl-0.9.8g.tar.gz` (sha256
0e26886845de95716c9f1b9b75c0e06e9d4075d2bdc9e11504eaa5f7ee901cf0). Files unchanged.

Kept: what the libraries' build reads. `Configure`, `config`, `Makefile`, `Makefile.org`,
`Makefile.shared`, `e_os.h`, `e_os2.h`; `crypto/`, `ssl/`, `engines/`, `util/`, `apps/` and
`tools/` whole; `test/Makefile` (Configure's `make links` enters the folder); the five files
of other folders that Debian's packaging diff changes (`VMS/VMSify-conf.pl`,
`Netware/do_tests.pl`, `os2/backwardify.pl`, `ms/uplink.pl`, `demos/tunala/configure.in`), so
that the diff applies whole; LICENSE. Left out: the rest of `test/`, `doc/`, `demos/`,
`certs/`, `times/`, `bugs/`, `perl/`, `shlib/`, `MacOS/`, `VMS/`, `Netware/`, `os2/` and `ms/`
but for the files named, the release's notes (README, INSTALL, CHANGES, NEWS, FAQ, ...), the
three binary sample files of `crypto/pkcs7/p7/` (`cert.p7c`, `smime.p7m`, `smime.p7s`), and
the archive's symbolic links (`include/openssl/*.h`, `apps/md4.c`, `test/*.c`): Configure
makes the links again, and the build adds the five it leaves out for the parts not built.

Built by the root file system's build (`cp/rootfs/Makefile`, `openssl`): a copy of this tree
with Debian's packaging diff of revision 0.9.8g-1 (`contrib/cp/openssl-0.9.8g-debian`) and
Sony's changes (`cp/rootfs/openssl-0.9.8g-sce.patch`), configured and built by OpenSSL's own
Configure and makefiles: libcrypto.so.0.9.8, libssl.so.0.9.8, the nine engines, the three
pkg-config files, /usr/lib/ssl/misc and /etc/ssl/openssl.cnf.

Built by the SDM driver's build (`cp/build/secure/linux/5_0_GROVER/drivers26/snsc/sdm/sdmdrv`,
its Makefile): aes_core.c and aes_cbc.c are copied into the driver's folder and compiled
there with the kernel's flags; include/ of the driver supplies the C library headers they
include and an empty opensslconf.h. Every function compiles to the original's bytes with
Sony CE Linux's GCC.

The programs' build (`cp/Makefile`, `programs`) copies the headers into one `openssl/` folder,
as OpenSSL's own build installs them, for cuiutil (`cp/confidential/sony/bin/cuiutil`).

License: the OpenSSL and SSLeay licenses (`LICENSE`).
