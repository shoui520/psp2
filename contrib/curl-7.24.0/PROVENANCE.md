# cURL 7.24.0 provenance

- Upstream: cURL (`https://curl.se/`, tag `curl-7_24_0`, released 2012-01-24)
- Archive: `curl-7.24.0.tar.gz`
- SHA-256: `0f96516d9d774e0d1d51aa73164f7e7a9c243953204bdf78abf76f18231c4199`
- License: curl License (`COPYING`)

## Kept vs omitted

- Kept unmodified upstream: `include/curl/*.h`, `lib/*.c`, `lib/*.h`, `COPYING`, `README`.
- Omitted: `src/` CLI tool, `tests/`, `docs/`, `packages/`, `m4/`, `vs/`, `projects/`, and autotools build scripts.

## Consumer

- `vsh/browsercore/psp2/ScePsp2Compat` (`vs0:data/external/webcore/ScePsp2Compat.suprx`; pinned by literal `"7.24.0"` version string and 28 exported `curl_*` symbols at `0x810916a8..0x810981a4`).
