# libjpeg-turbo 1.3.1 provenance

- Upstream: libjpeg-turbo (`https://github.com/libjpeg-turbo/libjpeg-turbo`, release `1.3.1`, IJG libjpeg 8d API)
- Archive: `libjpeg-turbo-1.3.1.tar.gz`
- SHA-256: `c132907417ddc40ed552fe53d6b91d5fecbb14a356a60ddc7ea50d6be9666fb9`
- License: IJG / Modified BSD / zlib (`LICENSE.txt`, `README`)

## Kept vs omitted

- Kept unmodified upstream: library `*.c` / `*.h`, `simd/jsimd_arm.c`, `simd/jsimd_arm_neon.S`, `simd/jsimd.h`, `simd/jsimdcfg.inc.h`, `simd/jsimd_none.c`, `LICENSE.txt`, `README`, `README-turbo.txt`.
- Omitted: CLI tools, x86/x86_64/MIPS SIMD assembly, Java wrapper, tests, testimages, docs, build scripts.

## Consumer

- `vsh/browsercore/psp2/ScePsp2Compat` (`vs0:data/external/webcore/ScePsp2Compat.suprx`; pinned by `ossver` — sole release matching `"Copyright (C) 2009-2014 D. R. Commander"`, `"JSIMD_FORCE_ARM_NEON"`, `"JSIMD_FORCE_NO_SIMD"`, and `"8d  15-Jan-2012"`).
