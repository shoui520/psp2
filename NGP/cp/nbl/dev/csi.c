/*
 * csi.c - the CSI channels: at most CSI_MAXCH, numbered in the order they register
 */
#include <sys/types.h>

#include "stand.h"
#include "csi.h"

static int csi_nch;
static struct csi_ch *csi_ch[CSI_MAXCH];

static struct csi_ch *
get_ch(int ch)
{

	if (ch >= 0 && ch < csi_nch)
		return (csi_ch[ch]);
#line 39
	NBL_ERR("CSI ch(%d) doesn't exist\n", ch);
	return (NULL);
}

int
csi_register_ch(struct csi_ch *csi)
{
	int ch;

	if (csi_nch >= CSI_MAXCH) {
#line 48
		NBL_ERR("Too many CSI channels\n");
		return (-1);
	}
	ch = csi_nch++;
	csi_ch[ch] = csi;
	return (ch);
}

const char *
csi_get_name(int ch, int index)
{
	struct csi_ch *csi;

	csi = get_ch(ch);
	if (csi == NULL)
		return ("");
	return ((*csi->ch_name)(csi, index));
}

int
csi_can_transfer(int ch)
{
	struct csi_ch *csi;

	csi = get_ch(ch);
	if (csi == NULL)
		return (0);
	return (csi->ch_transfer != NULL);
}

int
csi_transfer(int ch, const void *txbuf, void *rxbuf, int len, int timeout)
{
	struct csi_ch *csi;

	csi = get_ch(ch);
	if (csi == NULL)
		return (-2);
	return ((*csi->ch_transfer)(csi, ch, txbuf, rxbuf, len, timeout));
}

int
csi_write(int ch, const void *buf, int len, int timeout)
{
	struct csi_ch *csi;

	csi = get_ch(ch);
	if (csi == NULL)
		return (-2);
	return ((*csi->ch_write)(csi, ch, buf, len, timeout));
}

int
csi_read(int ch, void *buf, int len, int timeout)
{
	struct csi_ch *csi;

	csi = get_ch(ch);
	if (csi == NULL)
		return (-2);
	return ((*csi->ch_read)(csi, ch, buf, len, timeout));
}
