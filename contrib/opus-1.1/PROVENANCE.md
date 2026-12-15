Upstream: Opus 1.1 (`opus-1.1.tar.gz`)
URL: https://archive.mozilla.org/pub/opus/opus-1.1.tar.gz
SHA-256: b9727015a58affcf3db527322bf8c4d2fcf39f5f6b8f15dbceca20206cbe1d95
License: 3-clause BSD (`COPYING`)

Kept:
- `COPYING`, `README`
- `include/` (public Opus headers)
- `src/` (`opus.c`, `opus_decoder.c`, `opus_private.h`)
- `celt/` (CELT decoder & common C sources and headers)
- `silk/` (SILK decoder & common C sources and headers, plus `silk/float/` headers)

Omitted:
- autotools/build scripts, `doc/`, `tests/`, `win32/`, `celt/tests/`, `celt/arm/`
- demo tools (`opus_demo.c`, `opus_compare.c`, `repacketizer_demo.c`, `opus_custom_demo.c`)
- encoder-only sources (`opus_encoder.c`, `opus_multistream*.c`, `repacketizer.c`, `analysis.c`, `mlp*.c`, `celt_encoder.c`, `silk/fixed/`, `silk/float/*.c`, and SILK encoder-only C files)

Built by:
- `vsh/app/ps4link/remoteplay/Gaikai` (`opus.cmake`, `vs0:app/NPXS10013/gaikai-player.suprx` and `vs0:app/NPXS10098/gaikai-player.suprx`)
