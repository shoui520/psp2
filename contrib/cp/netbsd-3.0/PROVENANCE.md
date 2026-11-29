NetBSD 3.0 (sys/lib for NBL)
============================

The devkit Communication Processor's boot loader (NBL, stage 2 of nbl.nui) is built on NetBSD's
standalone libraries: libsa ("NetBSD:%s:libsa", the network boot code, printf) and libkern
(the string functions, the 64-bit and 32-bit division, SHA-1, random). Their code is NetBSD 3.0's
(3.0, 3.1 and 3.1.1 have the same sys/lib; 4.0 drops two of libsa's messages stage 2 has). This
tree is the pristine upstream release, kept to the files a build reads. It is the CP's own copy:
`contrib/netbsd-3.0` holds the files net_ps builds.

Upstream: the NetBSD 3.0 release's kernel source set,
https://archive.netbsd.org/pub/NetBSD-archive/NetBSD-3.0/source/sets/syssrc.tgz
(sha256 716e5b7e1940fa83320f7029c59dcd7d65924c4521e2728343b32711a8627d9e), its `usr/src/sys`
folder kept here as `sys`. Files unchanged.

Kept: libkern's C files that NBL links (bcmp, bcopy, bswap16, bswap32, ffs, htonl, htons,
inet_addr, intoa, memchr, ntohl, ntohs, qdivrem, random, sha1, strcasecmp, strcat, strchr, strcmp,
strcpy, strlen, strncasecmp, strncmp, strncpy, strrchr, strtoul, udivdi3, umoddi3), `arch/arm/divsi3.S` and `arch/arm/memmove.S`, `libkern.h`,
`quad.h`, and the headers they read from `sys/sys`, `sys/arch/arm/include` and
`sys/arch/evbarm/include` (the build's `machine`). Left out: every other file of the set.

Built by the NBL build (`cp/nbl/Makefile`), with Sony's changes (`cp/nbl/netbsd-3.0-nbl.patch`:
endian_machdep.h, sha1.c, strtoul.c) applied to a copy in the build folder. Every libkern C
function and divsi3.S then compile to the original's bytes with Sony CE Linux's GCC 4.1.2
(5.0.2.8). Stage 2's memmove.S has one more change, not in the patch yet: in the forward copy
from a source one byte past a word boundary its little-endian shifts are the right way round.

Which release: libkern and libsa have the same code in 2.0, 2.1, 3.0, 3.1 and 3.1.1, except
sha1.c. Stage 2's SHA1Final keeps its two padding strings in static arrays (sha1.c 1.8, in 3.0;
2.x pass string literals), and `__qdivrem` gets its stack slots only with 3.0's headers, so 3.0
it is; its sha1.c 1.8.10.1 makes the workspace local where stage 2's is static (see the patch).

License: the BSD licenses in the files (`LICENSE`).
