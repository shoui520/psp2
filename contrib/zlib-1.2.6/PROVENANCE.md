# zlib 1.2.6 provenance

- Upstream: zlib (`https://zlib.net/fossils/zlib-1.2.6.tar.gz`, released 2012-01-29)
- Archive: `zlib-1.2.6.tar.gz`
- SHA-256: `21235e08552e6feba09ea5e8d750805b3391c62fb81c71a235c0044dc7a8a61b`
- License: zlib License (`README`, `zlib.h`)

## Kept vs omitted

- Kept unmodified upstream: top-level library `*.c` / `*.h`, `README`.
- Omitted: `contrib/`, `examples/`, `test/`, `doc/`, platform build scripts.

## Consumer

- `vsh/browsercore/psp2/ScePsp2Compat` (`vs0:data/external/webcore/ScePsp2Compat.suprx`; pinned by literal `"1.2.6"` version string and exported `deflate*`/`inflate*`/`uncompress` symbols at `0x812a867e..0x812ad4b8`).
