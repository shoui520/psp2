Upstream: Google Protocol Buffers 2.4.1 (`protobuf-2.4.1.tar.gz`)
URL: https://github.com/protocolbuffers/protobuf/releases/download/v2.4.1/protobuf-2.4.1.tar.gz
SHA-256: eac6969b617f397247e805267da2b0db3ff9e5a9163b123503a192fbb5776567
License: 3-clause BSD (`COPYING.txt`)

Kept:
- `COPYING.txt`, `README.txt`, `CHANGES.txt`
- `src/google/protobuf/` (runtime C++ sources and headers)
- `src/google/protobuf/io/` (stream and tokenizer C++ sources and headers)
- `src/google/protobuf/stubs/` (platform stub C++ sources and headers)

Omitted:
- `src/google/protobuf/compiler/`, `src/google/protobuf/testing/`, `src/google/protobuf/testdata/`, `*_unittest.cc`, `*_test.cc`
- `java/`, `python/`, `examples/`, `gtest/`, `vsprojects/`, autotools/build scripts

Built by:
- `vsh/app/ps4link/remoteplay/Gaikai` (`protobuf.cmake`, `vs0:app/NPXS10013/gaikai-player.suprx` and `vs0:app/NPXS10098/gaikai-player.suprx`)
