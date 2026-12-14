/*
 * nblver_nblargs.c - NBL's version for Linux, in NBLArgs ("nblver")
 *
 * The record is the kernel's struct nblver_nblargs_t, kept after the SDM info in the
 * platform's NBLArgs param area.
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>
#include <linux/nblver_nblargs.h>

#include "stand.h"
#include "nblargs.h"
#include "sdm_nblargs.h"
#include "nbl.h"

/* add NBL's version to NBLArgs; 0, or -1 */
int
nblver_nblargs_add(void)
{
	struct nblver_nblargs_t *nv;
	struct nbl_version *ver;
	int ret;

	nv = (struct nblver_nblargs_t *)&nblargs_param[SDM_NBLARGS_SIZE];
	memset(nv, 0, sizeof(*nv));
	nv->version = NBLVER_VER;
	nv->magic = NBLVER_MAGIC;
	if ((ver = nbl_get_version()) == NULL) {
#line 58
		NBL_ERR("Failed to get NBL version\n");
		return (-1);
	}
	if (ver->base != NULL)
		snprintf(nv->base, sizeof(nv->base), "%s", ver->base);
	if (ver->rel != NULL)
		snprintf(nv->rel, sizeof(nv->rel), "%s", ver->rel);
	if (ver->extra != NULL)
		snprintf(nv->extra, sizeof(nv->extra), "%s", ver->extra);
	ret = nblargs_add(NBLVER_NBLARGS_KEY, (u_int32_t)nv, sizeof(*nv), NULL);
	if (ret < 0) {
#line 79
		NBL_ERR("Failed to add NBL version as an entry of NBLArgs\n");
	}
	return (ret);
}
