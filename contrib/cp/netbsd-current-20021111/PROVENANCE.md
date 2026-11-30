NetBSD-current, 2002-11-11 (for NBL)
====================================

The devkit Communication Processor's boot loader (NBL, stage 2 of nbl.nui) is built on NetBSD's
standalone libraries: libsa ("NetBSD:%s:libsa", the network boot code, printf) and libkern (the
string functions, the 64-bit and 32-bit division, SHA-1, random, memcpy and memset), with
sys/dev's clock_subr.c, ddb's line editor and output code (sys/ddb) and the ftp program's
completion (usr.bin/ftp/complete.c). Their code is
no NetBSD release's but NetBSD-current's of the first half of November 2002. This tree is that
snapshot, pristine, kept to the files a build reads. It is the CP's own copy:
`contrib/netbsd-2.1` and `contrib/netbsd-3.0` hold the files net_ps builds.

Upstream: the NetBSD source repository's git mirror (https://github.com/NetBSD/src), commit
0722fc85a07ced44c8b73118a15b3407b68ad296 (2002-11-11 23:56:46 UTC), its `sys`, `usr.bin`, `lib`
and `include` folders kept here under their names. Each file's git blob hash was checked against
that commit's. Files unchanged.

Which snapshot: stage 2's code fixes its date between two changes to the tree.
* After 2002-10-20: `__qdivrem` has the unsigned-int digit code of qdivrem.c 1.9 (2002-10-20).
* Before 2002-11-12: libsa's strerror() knows error numbers up to 85 (ELAST), which
  sys/errno.h raised on 2002-11-12.
Stage 2 agrees with the tree of that window, and not with later ones, in every other file it
was compared on: strtoul.c 1.5 (replaced on 2003-06-07), sha1.c 1.6 with its static workspace
(changed on 2003-09-23), libsa's strerror() as a switch (a table since 2003-02-01) and
ether_sprintf() inside ether.c (its own file since 2003-03-12); and C strcmp (arm's strcmp.S
came on 2002-11-16). Any commit of the window will do; this is its last.

Kept: libkern's C files that NBL links (bcmp, bcopy, bswap16, bswap32, ffs, htonl, htons,
inet_addr, intoa, memchr, ntohl, ntohs, qdivrem, random, sha1, strcasecmp, strcat, strchr,
strcmp, strcpy, strlen, strncasecmp, strncmp, strncpy, strrchr, strtoul, udivdi3, umoddi3),
`arch/arm/divsi3.S`, `memcpy.S` (memcpy and memmove) and `memset.S`, `libkern.h`, `quad.h`;
libsa's files NBL links so far (alloc, arp, bootp, bzero, close, closeall, cread, dev, dev_net,
errno, ether, files, fstat, globals, in_cksum, ioctl, loadfile, loadfile_elf32, lseek, memcmp,
net, netif, open, panic, printf, read, snprintf, sprintf, strerror, subr_prf, tftp, twiddle,
udp, write) and its headers; and the headers they read from `sys/sys` (exec.h, exec_aout.h and
exec_elf.h among them), `sys/net`, `sys/netinet`, `sys/netinet6`, `sys/altq`, `sys/lib/libz`
(zlib.h, zconf.h), `sys/arch/arm/include` and `sys/arch/evbarm/include` (the build's `machine`);
`sys/dev/clock_subr.c` and `clock_subr.h`, with `sys/sys/systm.h`; `sys/sys/disklabel_mbr.h`
(NBL's MBR code), `sys/netinet/ip_icmp.h` (1.17, its ping) and `sys/sys/syslog.h` (1.23, the
names of its syslog file system); `sys/ddb/db_input.c` (1.19), `db_output.c` (1.27) and
`db_output.h` (the shell's line editor); `usr.bin/ftp/complete.c` (1.38),
`lib/libc/stdlib/qsort.c` (1.12) and `include/stringlist.h`; `sys/dev/mii/mii_bitbang.c` (1.5),
`mii_bitbang.h` and `mii.h` (the MII bit-bang code NBL links with its drivers); `sys/arch/arm/include/armreg.h` (1.21, the
CP15 cache type register's fields for NBL's cache setup). Left out: every
other file of the tree.

Built by the NBL build (`cp/nbl/Makefile`), with Sony's changes
(`cp/nbl/netbsd-current-20021111-nbl.patch`: endian_machdep.h, Sony's evbarm loadfile_machdep.h,
and libsa's stand.h, net.h, netif, alloc, arp, bootp, close, cread, dev_net, fstat, globals,
in_cksum, ioctl, loadfile, lseek, open, read, subr_prf, tftp, udp and write, Sony's
format_bytes.c, complete.c and qsort.c, ddb's db_input.c, db_output.c and db_output.h, and
mii_bitbang.c and mii_bitbang.h: the ops alone, without a device, and udelay() for delay())
applied to a copy in the build folder; tftp.c reads glibc 2.7's `<arpa/tftp.h>`
(`contrib/cp/glibc-2.7`). Every libkern function and the three assembly files then compile to
the original's bytes with Sony CE Linux's GCC 4.1.2 (5.0.2.8), and so do ddb's and the libsa
functions except subr_prf's kprintn, kprintq and kdoprnt, bootp's bootp(), open.c's oopen(),
qsort() and complete.c's complete_filename() (the same code in another register allocation or
block layout). The exception in libkern is `__qdivrem`, whose stack slots come out in another
order: GCC breaks ties between them by declaration order, and the headers Sony built with
declared more than this tree's (two more inline functions in sys/endian.h are enough to give the
original's bytes). The code is the same otherwise.

License: the BSD licenses in the files (`LICENSE`).
