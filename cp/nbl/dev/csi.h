/*
 * csi.h - the EMMA Mobile's clocked serial interfaces (CSI, its SPI), as channels
 *
 * A driver registers a channel's methods and gets its number; the wrappers find the
 * channel by its number and call the method with it (and the number), -2 if there is
 * no such channel. Stage 2 registers none.
 */
#ifndef _NBL_CSI_H_
#define _NBL_CSI_H_

#define	CSI_MAXCH	3

struct csi_ch {
	int	(*ch_read) __P((struct csi_ch *, u_char, void *, int, int));
	int	(*ch_write) __P((struct csi_ch *, u_char, const void *, int, int));
	int	(*ch_transfer) __P((struct csi_ch *, u_char, const void *, void *, int, int));
	const char *(*ch_name) __P((struct csi_ch *, int));
};

int	csi_register_ch __P((struct csi_ch *));	/* its number, or -1 */
const char *csi_get_name __P((int, int));	/* "" if there is no channel */
int	csi_can_transfer __P((int));		/* it has a transfer method */
int	csi_transfer __P((int, const void *, void *, int, int));
int	csi_write __P((int, const void *, int, int));
int	csi_read __P((int, void *, int, int));

#endif /* !_NBL_CSI_H_ */
