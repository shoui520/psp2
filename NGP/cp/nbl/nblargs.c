/*
 * nblargs.c - NBLArgs, the region of keyed entries NBL hands to Linux
 *
 * The platform gives NBL the region (nblargs_init()); NBL and the user programs add
 * entries to it, find them by key and change them. Linux reads the region at its fixed
 * address (drivers/char/snsc_nblargs.c), so its layout is the kernel's struct nblargs.
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "nblargs.h"
#include "nbl.h"

#define NBLARGS_REGION_SIZE	4096

static struct nblargs *nblargs_region;

/* a new entry of key, addr, size and param; 0, or -1 */
int
nblargs_add(char *key, u_int32_t addr, u_int32_t size, char *param)
{
	struct nblargs_entry *e;
	int keylen, paramlen;

	if (nblargs_region == NULL) {
#line 39
		NBL_ERR("NBLArgs region is not initialized.\n");
		return (-1);
	}
	if (nblargs_region->magic != NBLARGS_MAGIC) {
#line 43
		NBL_ERR("NBLArgs region may be corrupted.\n");
		return (-1);
	}
	e = nblargs_region->pNext;
	if (e >= nblargs_region->pMax) {
#line 48
		NBL_ERR("NBLArgs region is full.\n");
		return (-1);
	}
	e->addr = addr;
	e->size = size;
	if (key != NULL) {
		keylen = strlen(key);
		if (keylen > NBLARGS_KEY_LEN) {
#line 63
			NBL_ERR("keylen(%d) > NBLARGS_KEY_LEN(%d)\n", keylen, NBLARGS_KEY_LEN);
			return (-1);
		}
		strncpy(e->key, key, keylen);
		e->keylen = keylen;
	}
	if (param != NULL) {
		paramlen = strlen(param);
		if (paramlen > NBLARGS_PARAM_LEN) {
#line 76
			NBL_ERR("paramlen(%d) > NBLARGS_PARAM_LEN(%d)\n", paramlen,
			    NBLARGS_PARAM_LEN);
			return (-1);
		}
		strncpy(e->param, param, paramlen);
		e->paramlen = paramlen;
	}
	nblargs_region->pNext++;
	return (0);
}

/* entry n from e; 1, 0 past the last entry, or -1 */
int
nblargs_set(u_int n, struct nblargs_entry *e)
{
	struct nblargs_entry *dst;

	if (nblargs_region == NULL) {
#line 106
		NBL_ERR("NBLArgs region is not initialized\n");
		return (-1);
	}
	if (nblargs_region->magic != NBLARGS_MAGIC) {
#line 111
		NBL_ERR("NBLArgs region may be corrupted.\n");
		return (-1);
	}
	if (n > NBLARGS_NUM_TABLE) {
#line 116
		NBL_ERR("Too large offset specified.\n");
		return (-1);
	}
	dst = nblargs_region->pHead + n;
	if (dst >= nblargs_region->pNext)
		return (0);
	memcpy(dst, e, sizeof(*dst));
	return (1);
}

/* entry n in *e; 1, 0 past the last entry, or -1 */
int
nblargs_get(u_int n, struct nblargs_entry **e)
{

	if (nblargs_region == NULL) {
#line 145
		NBL_ERR("NBLArgs region is not initialized\n");
		return (-1);
	}
	if (nblargs_region->magic != NBLARGS_MAGIC) {
#line 150
		NBL_ERR("NBLArgs region may be corrupted.\n");
		return (-1);
	}
	if (n > NBLARGS_NUM_TABLE) {
#line 155
		NBL_ERR("Too large offset specified.\n");
		return (-1);
	}
	*e = nblargs_region->pHead + n;
	return (*e < nblargs_region->pNext);
}

/* the entry of key: its addr, size and param; 0, or -1 */
int
nblargs_set_key(char *key, u_int32_t addr, u_int32_t size, char *param)
{
	struct nblargs_entry *e;
	u_int32_t keylen;
	int paramlen, i, ret;

	e = NULL;
	if (nblargs_region == NULL) {
#line 192
		NBL_ERR("NBLArgs region is not initialized.\n");
		return (-1);
	}
	if (nblargs_region->magic != NBLARGS_MAGIC) {
#line 196
		NBL_ERR("NBLArgs region may be corrupted.\n");
		return (-1);
	}
	if (key == NULL) {
#line 201
		NBL_ERR("Invalid key specified.\n");
		return (-1);
	}
	keylen = strlen(key);
	if (keylen == 0) {
#line 206
		NBL_ERR("Null key length.\n");
		return (-1);
	}
	paramlen = 0;
	if (param != NULL) {
		paramlen = strlen(param);
		if (paramlen > NBLARGS_PARAM_LEN) {
#line 213
			NBL_ERR("paramlen(%d) > NBLARGS_PARAM_LEN(%d)\n", paramlen,
			    NBLARGS_PARAM_LEN);
			return (-1);
		}
	}
	for (i = 0; i < NBLARGS_NUM_TABLE; i++) {
		ret = nblargs_get(i, &e);
		if (ret < 0) {
#line 222
			NBL_ERR("nblargs_get() returned error.\n");
			return (-1);
		}
		if (ret == 0) {
#line 226
			NBL_ERR("Key=\"%s\" not found\n", key);
			return (-1);
		}
		if (e->keylen != 0 &&
		    strncmp(key, e->key, e->keylen < keylen ? keylen : e->keylen) == 0) {
			e->addr = addr;
			e->size = size;
			e->paramlen = paramlen;
			if (param != NULL)
				strncpy(e->param, param, paramlen);
			return (0);
		}
	}
	return (0);
}

/* the entry of key in na; 0, or -1 */
int
nblargs_get_key(char *key, struct nblargs_entry *na)
{
	struct nblargs_entry *e;
	u_int32_t keylen;
	int i, ret;

	e = NULL;
	if (nblargs_region == NULL) {
#line 267
		NBL_ERR("NBLArgs region is not initialized.\n");
		return (-1);
	}
	if (nblargs_region->magic != NBLARGS_MAGIC) {
#line 271
		NBL_ERR("NBLArgs region may be corrupted.\n");
		return (-1);
	}
	if (key == NULL || na == NULL) {
#line 276
		NBL_ERR("Null pointer specified.\n");
		return (-1);
	}
	keylen = strlen(key);
	if (keylen == 0) {
#line 281
		NBL_ERR("Null Key length.\n");
		return (-1);
	}
	for (i = 0; i < NBLARGS_NUM_TABLE; i++) {
		ret = nblargs_get(i, &e);
		if (ret < 0) {
#line 288
			NBL_ERR("nblargs_get() returned error.\n");
			return (-1);
		}
		if (ret == 0) {
#line 292
			NBL_ERR("Key=\"%s\" not found\n", key);
			return (-1);
		}
		if (e->keylen != 0 &&
		    strncmp(key, e->key, e->keylen < keylen ? keylen : e->keylen) == 0) {
			memcpy(na, e, sizeof(*na));
			return (0);
		}
	}
	return (0);
}

/* the region at region, empty; once */
void
nblargs_init(void *region)
{
	struct nblargs *p;

	p = region;
	if (nblargs_region != NULL) {
#line 320
		NBL_ERR("nblargs_init() called twice, not initializing.\n");
		return;
	}
	memset(p, 0, NBLARGS_REGION_SIZE);
	dcache_wbinv_all();
	nblargs_region = p;
	p->magic = NBLARGS_MAGIC;
	p->pHead = &p->first_entry;
	p->pNext = p->pHead;
	p->pMax = p->pHead + (NBLARGS_REGION_SIZE - ((char *)p->pHead - (char *)p)) /
	    sizeof(struct nblargs_entry);
}
