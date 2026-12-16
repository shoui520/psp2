# libxml2 2.8.0 provenance

- Upstream: GNOME libxml2 (`https://download.gnome.org/sources/libxml2/2.8/libxml2-2.8.0.tar.xz`, released 2012-05-23)
- Archive: `libxml2-2.8.0.tar.xz`
- SHA-256: `7e1425c8fc1e7514771447574d380014b69f1d62e42f83ce252c3eb4c7d3fa54`
- License: MIT (`Copyright`, `COPYING`)

## Kept vs omitted

- Kept unmodified upstream: top-level library `*.c` / `*.h`, `include/libxml/*.h`, `Copyright`, `COPYING`, `README`, `AUTHORS`.
- Omitted: CLI tools (`xmllint`, `xmlcatalog`), tests, docs, Python bindings, `win32/`, `macos/`, `vms/`, autotools scripts.

## Consumer

- `vsh/browsercore/psp2/ScePsp2Compat` (`vs0:data/external/webcore/ScePsp2Compat.suprx`; pinned by `ossver` — sole release containing all 18 discriminating message literals).
