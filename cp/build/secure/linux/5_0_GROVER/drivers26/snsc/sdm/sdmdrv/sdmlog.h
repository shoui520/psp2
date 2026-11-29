/*
 * sdmlog.h - the SDM log
 *
 * The SDM log keeps short messages from NBL and Linux in the SDM wear-levelled log
 * "sdmlog": each chunk is a header with the time its first message was added, then the
 * messages, 0-terminated. Messages are gathered in memory (sdmlog_add_async()) and a full
 * chunk is written when the next message does not fit, or by sdmlog_sync().
 * sdmlog_add_intr() adds one from an interrupt, where nothing can be written.
 *
 * The platform gives the log its lock, memory and time (sdmlog_proc.c on Linux).
 */
#ifndef SDMLOG_H
#define SDMLOG_H

#ifdef __KERNEL__
#include <asm/semaphore.h>
#endif

/* the log's errors */
#define SDMLOG_ERR_NOTOPEN	(-2001)		/* not open, or the image did not open */
#define SDMLOG_ERR_IO		(-2002)
#define SDMLOG_ERR_INVAL	(-2003)
#define SDMLOG_ERR_TRUNCATED	(-2004)		/* the message's end did not fit */
#define SDMLOG_ERR_NOMEM	(-2005)

/* sdmlog_proc.c: the log's lock, memory and time, from the platform */
#ifdef __KERNEL__
extern struct semaphore sdmlog_semlock;
#endif
extern unsigned long sdmlog_flags_saved;	/* sdmlog_intr_lock()'s interrupt state */

void sdmlog_copy_to_user(char *to, const char *from, unsigned int n);
int sdmlog_gettime(void);
void sdmlog_intr_unlock(void);
void sdmlog_intr_lock(void);
void sdmlog_free(void *ptr, unsigned int size);
void *sdmlog_malloc(unsigned int size);

/* sdmlog.c */
int sdmlog_sync(void);
int sdmlog_add_intr(const char *msg);
int sdmlog_add_async(const char *msg);
int sdmlog_add(const char *msg);
int sdmlog_read(char *buf, unsigned int count, int *pos);
int sdmlog_open(void);
int sdmlog_close(void);
int sdmlog_clear(void);
int sdmlog_show(void);

#endif /* SDMLOG_H */
