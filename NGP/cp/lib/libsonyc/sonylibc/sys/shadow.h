/*
 * The shadow password file, as Linux's <shadow.h> has it.
 */
#ifndef _SONYLIBC_SYS_SHADOW_H_
#define _SONYLIBC_SYS_SHADOW_H_

#include <sys/types.h>

#include <stdio.h>

#define SHADOW	"/etc/shadow"

struct spwd {
	char		*sp_namp;	/* login name */
	char		*sp_pwdp;	/* encrypted password */
	long		 sp_lstchg;	/* day of the last change */
	long		 sp_min;	/* days until a change is allowed */
	long		 sp_max;	/* days until a change is required */
	long		 sp_warn;	/* days of warning before that */
	long		 sp_inact;	/* days until the account is inactive */
	long		 sp_expire;	/* day the account expires */
	unsigned long	 sp_flag;	/* not used */
};

void		 setspent(void);
void		 endspent(void);
struct spwd	*getspnam(const char *);
int		 fgetspent_r(FILE *, struct spwd *, char *, size_t, struct spwd **);
int		 putspent(const struct spwd *, FILE *);
int		 lckpwdf(void);
int		 ulckpwdf(void);

#endif /* _SONYLIBC_SYS_SHADOW_H_ */
