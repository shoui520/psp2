Upstream: usrsctp (git commit `9ad9077d91b53139a27b8edd10b6e31275f71d24`)
URL: https://github.com/sctplab/usrsctp/archive/9ad9077d91b53139a27b8edd10b6e31275f71d24.tar.gz
SHA-256: ec96f4403ad7b1ed09de024dcde568532d684bf9a3f18f73d837034385d6555e
License: 3-clause BSD (per-file headers)

Kept:
- `usrsctplib/` (complete userspace SCTP library C sources and headers)

Omitted:
- `programs/` (example clients/servers), `Manual.tex`, autotools/nmake build scripts

Built by:
- `vsh/app/ps4link/remoteplay/Gaikai` (`usrsctp.cmake`, `vs0:app/NPXS10013/gaikai-player.suprx` and `vs0:app/NPXS10098/gaikai-player.suprx`)
