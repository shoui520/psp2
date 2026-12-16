# OpenSSL 1.0.1l provenance

- Upstream: OpenSSL (`https://github.com/openssl/openssl`, tag `OpenSSL_1_0_1l`, released 2015-01-15)
- Archive: `openssl-1.0.1l.tar.gz`
- SHA-256: `721fd311dc1d825624c8abd0cc2ca53e141024b662dcce30da910aa503f24266`
- License: OpenSSL License / Original SSLeay License (`LICENSE`)

## Kept vs omitted

- Kept unmodified upstream: `e_os.h`, `e_os2.h`, `LICENSE`, `README`, `crypto/arm_arch.h`, `crypto/armv4cpuid.S`, all non-test C sources and headers under `crypto/`, `ssl/`, and `engines/ccgost/`, the 6 ARMv4 assembly generators (`aes-armv4.pl`, `armv4-gf2m.pl`, `ghash-armv4.pl`, `sha1-armv4-large.pl`, `sha256-armv4.pl`, `sha512-armv4.pl`) and their unmodified `perl <script>.pl void` outputs (`.S`), plus copies of the public `crypto/` and `ssl/` headers in `include/openssl/` matching OpenSSL's `Configure` header layout.
- Omitted: `apps/`, `test/`, `doc/`, `demos/`, other `engines/`, `tools/`, `util/`, `ms/`, `MacOS/`, `Netware/`, `VMS/`, `os2/`, `perl/`, `bugs/`, `certs/`, `shlib/`, `times/`, unused `crypto/*/asm/` architectures, and build scripts/Makefiles.

## Consumers

- `vsh/app/ps4link/remoteplay/Gaikai` (`vs0:app/NPXS10013/gaikai-player.suprx` and `vs0:app/NPXS10098/gaikai-player.suprx`).
- `vsh/browsercore/psp2/ScePsp2Compat` (`vs0:data/external/webcore/ScePsp2Compat.suprx`; pinned by `SSLeay() == 0x100010cf` and `__LINE__` matches in `s3_srvr.c`, `s3_cbc.c`, `t1_lib.c`, `rsa_pk1.c`, `evp_enc.c`, `ssl_asn1.c`).
