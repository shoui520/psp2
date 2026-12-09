/*
 * trf.h - the TRF library: an open TRF file, its entry point, load address and length, and
 * its image loaded at an address (verified, unless the caller asks otherwise)
 */
#ifndef _TRF_H_
#define _TRF_H_

struct trf;

int	trf_open __P((struct trf **, const char *));
int	trf_get_entry __P((struct trf *, u_long *));
int	trf_get_load_addr __P((struct trf *, u_long *));
int	trf_get_size __P((struct trf *, u_long *));
int	trf_load __P((struct trf *, u_long, int));
int	trf_close __P((struct trf *));

#endif /* !_TRF_H_ */
