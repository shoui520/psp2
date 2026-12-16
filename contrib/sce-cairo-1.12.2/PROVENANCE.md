# Sony cairo 1.12.2 (`cairo-200.zip`) provenance

- Upstream: Sony PlayStation Vita published OSS drop (`https://www.playstation.com/en-us/oss/ps-vita/`, `cairo-200.zip`, based on upstream cairo 1.12.2)
- Archive: `cairo-200.zip`
- SHA-256: `3c185879ac32b7cb8621cec9d2264a554e0d8cee5e62434f8ccbb43ed8037d2f`
- License: GNU Lesser General Public License v2.1 / Mozilla Public License v1.1 (`COPYING`, `COPYING-LGPL-2.1`, `COPYING-MPL-1.1`)

## Kept vs omitted

- Kept unmodified from Sony's drop: `src/*.c`, `src/*.h` (including Sony's `cairo-features.h`, `cairo-supported-features.h`, and backend-to-user transform additions), `COPYING*`, `README`, `AUTHORS`.
- Omitted: `boilerplate/`, `build/`, `doc/`, `perf/`, `test/`, `util/`, `src/win32/`, `src/drm/`, `src/skia/`.

## Consumer

- `vsh/browsercore/psp2/ScePsp2Compat` (`vs0:data/external/webcore/ScePsp2Compat.suprx`; 166 exported `cairo_*` symbols at `0x8100bd30..0x8102bef4`).
