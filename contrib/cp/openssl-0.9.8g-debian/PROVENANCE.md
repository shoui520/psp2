Debian's packaging of OpenSSL 0.9.8g, revision 1
================================================

The devkit Communication Processor's libcrypto and libssl are OpenSSL 0.9.8g as Debian
packaged it: every symbol carries the version `OPENSSL_0.9.8` (Debian's linker version
script, `openssl.ld`), the libraries are configured for Debian's target `debian-arm`
(`-DL_ENDIAN -DTERMIO -O2 -g -Wall`), and /etc/ssl/openssl.cnf and /usr/lib/ssl/misc are
the files the patched tree gives. The first revision, 0.9.8g-1, is the one whose target
has no `-Wa,--noexecstack` and whose features are the libraries' (no TLS extensions).

Upstream: `openssl_0.9.8g-1.diff.gz` of Debian's source package openssl 0.9.8g-1, from
snapshot.debian.org (the archive names the file by its SHA-1,
191927891ac545523166723a7e5cae37c0c48b0c). Kept: the diff, uncompressed and unchanged
(`openssl_0.9.8g-1.diff`, sha256
31d3a113c910533a9289e0977d54ad68422466def664ee43767a80c251a90961). It applies to
`contrib/cp/openssl-0.9.8g` with `patch -p1`.

Built by the root file system's build (`cp/rootfs/Makefile`, `openssl`), which applies it
to a copy of the release and then Sony's changes (`cp/rootfs/openssl-0.9.8g-sce.patch`).

License: the diff changes OpenSSL's files, under OpenSSL's licenses
(`contrib/cp/openssl-0.9.8g/LICENSE`); its `debian/` folder carries Debian's own copyright
file (`debian/copyright` in the diff).
