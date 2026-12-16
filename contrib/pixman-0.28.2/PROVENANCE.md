# pixman 0.28.2 provenance

- Upstream: pixman (`https://www.cairographics.org/releases/`, release `0.28.2`; identical to `0.28.0` on ARM)
- Archive: `pixman-0.28.2.tar.gz`
- SHA-256: `2afac9006adbc3fba28830007d7a9521b118d516342478dfe7818ffe4aeb9b55`
- License: MIT (`COPYING`)

## Kept vs omitted

- Kept unmodified upstream: `pixman/` common, ARM/NEON, and arch dispatch stubs (`pixman-x86.c`, `pixman-ppc.c`, `pixman-mips.c`) `.c`, `.h`, `.S` sources, `COPYING`, `README`, `AUTHORS`.
- Omitted: non-ARM SIMD backends (`mmx`, `sse2`, `vmx`, `mips`, `loongson`, `iwmmxt`), `demos/`, `test/`, autotools scripts.

## Consumer

- `vsh/browsercore/psp2/ScePsp2Compat` (`vs0:data/external/webcore/ScePsp2Compat.suprx`; pinned by `ossmatch` — `combine_over_u`, `general_composite_rect`, `compute_image_info`, `bits_image_fetch_pixel_filtered` exact only for 0.28.x).
