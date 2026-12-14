/*
 * What a debugger gives the thread debugging library: the functions that read and write
 * the process it debugs. The interface of Solaris' and the GNU C library's
 * <proc_service.h>, as far as libsonythread_db uses it.
 */

#ifndef _PROC_SERVICE_H_
#define _PROC_SERVICE_H_

#include <sys/types.h>

typedef enum {
	PS_OK,			/* generic "call succeeded" */
	PS_ERR,			/* generic error */
	PS_BADPID,		/* bad process handle */
	PS_BADLID,		/* bad lightweight process identifier */
	PS_BADADDR,		/* bad address */
	PS_NOSYM,		/* could not find the symbol */
	PS_NOFREGS		/* no floating point registers */
} ps_err_e;

typedef pid_t	lwpid_t;
typedef void	*psaddr_t;

/* the registers the kernel's ptrace() gives: 18 words, and the floating point state */
typedef unsigned long	prgregset_t[18];
typedef struct user_fp	prfpregset_t;

/* the debugger's own description of the process */
struct ps_prochandle;

ps_err_e ps_pglobal_lookup(struct ps_prochandle *, const char *, const char *,
	    psaddr_t *);
ps_err_e ps_pdread(struct ps_prochandle *, psaddr_t, void *, size_t);
ps_err_e ps_pdwrite(struct ps_prochandle *, psaddr_t, const void *, size_t);
ps_err_e ps_lgetregs(struct ps_prochandle *, lwpid_t, prgregset_t);
ps_err_e ps_lsetregs(struct ps_prochandle *, lwpid_t, const prgregset_t);
ps_err_e ps_lgetfpregs(struct ps_prochandle *, lwpid_t, prfpregset_t *);
ps_err_e ps_lsetfpregs(struct ps_prochandle *, lwpid_t, const prfpregset_t *);
pid_t	ps_getpid(struct ps_prochandle *);

#endif /* !_PROC_SERVICE_H_ */
