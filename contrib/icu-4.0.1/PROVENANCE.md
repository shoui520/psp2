# ICU4C 4.0.1 provenance

- Upstream: ICU4C (`https://github.com/unicode-org/icu`, release `release-4-0-1`)
- Archive: `icu4c-4_0_1-src.tgz`
- SHA-256: `fe4d33cc7393c355df7b13080e1c3717ec1acac2f8cfe452b691f33c5f467259`
- License: ICU License (`license.html`)

## Kept vs omitted

- Kept unmodified upstream: `source/common/`, `source/i18n/`, and `source/stubdata/stubdata.c` `.c`, `.cpp`, `.h` sources, `license.html`, `readme.html`.
- Omitted: `source/data/`, `source/test/`, `source/tools/`, `source/samples/`, `source/layout/`, `source/layoutex/`, `source/io/`, `source/extra/`, packaging and build scripts.

## Consumer

- `vsh/browsercore/psp2/ScePsp2Compat` (`vs0:data/external/webcore/ScePsp2Compat.suprx`; pinned by literal `"4.0.1"` and `"icudt40l"` strings, built with `U_DISABLE_RENAMING=1`).
