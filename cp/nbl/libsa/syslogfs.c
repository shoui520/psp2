#include <sys/param.h>
#include <sys/socket.h>
#include <lib/libkern/libkern.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/in_systm.h>
#define	SYSLOG_NAMES
#include <sys/syslog.h>

#include "stand.h"
#include "net.h"
#include "netif.h"

/*
 * The syslog file system: a file opened for writing on the network device
 * ("net:syslog:facility.level") is sent to the boot server's syslog, in messages of that
 * priority that start "<priority>nbl: ".
 *
 * pencode() and decode() are 4.4BSD logger(1)'s (usr.bin/logger/logger.c), as Sony changed
 * them, under its licence:
 *
 * Copyright (c) 1983, 1993
 *	The Regents of the University of California.  All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. All advertising materials mentioning features or use of this software
 *    must display the following acknowledgement:
 *	This product includes software developed by the University of
 *	California, Berkeley and its contributors.
 * 4. Neither the name of the University nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#define	SYSLOG_PORT	514	/* syslog's UDP port */

struct syslogfs {
	struct iodesc	*sf_desc;		/* the network device's socket */
	char		sf_header[38];		/* "<priority>nbl: " */
	int		sf_headerlen;
};

/*
 *  Decode a symbolic name to a numeric value
 */
static int
decode(name, codetab)
	char *name;
	CODE *codetab;
{
	CODE *c;

	if (isdigit(*name))
		return (atoi(name));

	for (c = codetab; c->c_name; c++)
		if (strcmp(name, c->c_name) == 0)
			return (c->c_val);

	return (-1);
}

/*
 *  Decode a symbolic priority ("facility.level") to a numeric value
 */
#line 81
static int
pencode(s)
	char *s;
{
	char *save;
	int fac, lev;

	for (save = s; *s && *s != '.'; ++s);
	if (*s) {
		*s = '\0';
		fac = decode(save, facilitynames);
		if (fac < 0)
			NBL_ERR("%s() unknown facility name: %s\n", __func__, save);
		*s++ = '.';
	}
	else {
		fac = 0;
		s = save;
	}
	lev = decode(s, prioritynames);
	if (lev < 0)
		NBL_ERR("%s() unknown priority name: %s\n", __func__, save);
	return ((lev & LOG_PRIMASK) | (fac & LOG_FACMASK));
}

/*
 * Open the syslog (`path' is its priority) on the network device, for writing.
 */
int
syslogfs_open(path, f)
	char *path;
	struct open_file *f;
{
	struct syslogfs *sf;
	u_short port;

	if ((f->f_flags & (F_READ | F_WRITE)) != F_WRITE)
		return (EINVAL);
	if ((sf = alloc(sizeof(*sf))) == NULL)
		return (ENOMEM);

	snprintf(sf->sf_header, sizeof(sf->sf_header), "<%d>nbl: ", pencode(path));
	sf->sf_headerlen = strlen(sf->sf_header);

	sf->sf_desc = socktodesc(*(int *)f->f_devdata);
	memcpy(&sf->sf_desc->myip, &myip[sf->sf_desc->io_netif->nif_index],
	    sizeof(struct in_addr));
	memcpy(&sf->sf_desc->destip, &servip[sf->sf_desc->io_netif->nif_index],
	    sizeof(struct in_addr));
	port = htons(SYSLOG_PORT);
	sf->sf_desc->myport = port;
	sf->sf_desc->destport = port;
	f->f_fsdata = sf;
	return (0);
}

int
syslogfs_close(f)
	struct open_file *f;
{
	free(f->f_fsdata, sizeof(struct syslogfs));
	f->f_fsdata = NULL;
	return (0);
}

int
syslogfs_read(f, start, size, resid)
	struct open_file *f;
	void *start;
	size_t size;
	size_t *resid;
{
	return (EINVAL);
}

/*
 * Send `size' bytes from `start' as messages, each after the header. -1 when one is not sent
 * whole; `resid' (if any) gets the bytes written (Sony's).
 */
int
syslogfs_write(f, start, size, resid)
	struct open_file *f;
	void *start;
	size_t size;
	size_t *resid;
{
	struct syslogfs *sf = f->f_fsdata;
	struct {
		u_char	header[HEADER_SIZE];
		char	msg[1024 - HEADER_SIZE];
	} wbuf;
	char *p = start;
	size_t left, n;
	ssize_t cc, len;

	left = size;
	while (left != 0) {
		len = sf->sf_headerlen;
		bcopy(sf->sf_header, wbuf.msg, len);
		n = sizeof(wbuf.msg) - len;
		if (left <= n)
			n = left;
		len += n;
		bcopy(p, wbuf.msg + sf->sf_headerlen, n);
		cc = sendudp(sf->sf_desc, wbuf.msg, len);
		p += n;
		left -= n;
		if (cc == -1 || cc != len)
			return (-1);
	}
	if (resid != NULL)
		*resid = size;
	return (0);
}

int
syslogfs_stat(f, sb)
	struct open_file *f;
	struct stat *sb;
{
	return (EINVAL);
}

off_t
syslogfs_seek(f, offset, where)
	struct open_file *f;
	off_t offset;
	int where;
{
	errno = EINVAL;
	return (-1);
}

int
syslogfs_ioctl(f, cmd, data)
	struct open_file *f;
	u_long cmd;
	void *data;
{
	return (EIO);
}
