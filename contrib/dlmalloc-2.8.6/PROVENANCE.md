# dlmalloc 2.8.6

Pristine upstream source: https://gee.cs.oswego.edu/pub/misc/malloc-2.8.6.c

Upstream identifies this file as version 2.8.6, dated Aug 29, 2012.
The source and its public-domain notice are preserved unchanged.

This is the user malloc heap of the WebKit processes (vs0:app/NPXS10083/eboot.bin and
vs0:app/NPXS10084/eboot.bin): one mspace with footers over kernel memory blocks. It needs no
patch: Sony's configuration is set by vsh/browsercore/psp2/SceWebKitProcess/user_malloc.c,
which includes this file.
