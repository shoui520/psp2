/*
 * NBL's password: its SHA-1, in hexadecimal, kept in the environment under a hidden name
 */
#ifndef _PASSWD_H_
#define _PASSWD_H_

#define	PASSWD_MIN	8	/* the shortest password */
#define	PASSWD_MAX	31	/* the longest */
#define	PASSWD_HASHLEN	41	/* its SHA-1 in hexadecimal, with the NUL */

/* what the calls return besides 0 and -1 */
#define	PASSWD_EFAIL	(-2)	/* not given right in five tries */
#define	PASSWD_EABORT	(-3)	/* the input was aborted (^C) */
#define	PASSWD_ESHORT	(-4)	/* shorter than PASSWD_MIN */
#define	PASSWD_ELONG	(-6)	/* longer than PASSWD_MAX */

char	*passwd_name __P((void));
char	*passwd_auto_name __P((void));
int	passwd_clear __P((void));
int	passwd_set __P((const char *));
int	passwd_hash __P((char *, const char *, const char *));
int	passwd_get __P((char *));
int	passwd_input __P((char *, const char *));
int	passwd_check __P((void));

#endif /* _PASSWD_H_ */
