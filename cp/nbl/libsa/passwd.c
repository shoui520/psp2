#include <sys/param.h>
#include <sys/sha1.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "nbl_mach.h"
#include "passwd.h"

/*
 * The environment's names for the password and for whether a missing one defaults to the
 * platform's ("off": it does not) are kept scrambled, each byte XORed with 0x55 and 0xaa in
 * turn.
 */
#define	SCRAMBLE(i, c)	((c) ^ ((i) & 1 ? 0xaa : 0x55))

static const char autoname[] = {	/* "auto_default_password" */
	SCRAMBLE(0, 'a'), SCRAMBLE(1, 'u'), SCRAMBLE(2, 't'), SCRAMBLE(3, 'o'),
	SCRAMBLE(4, '_'), SCRAMBLE(5, 'd'), SCRAMBLE(6, 'e'), SCRAMBLE(7, 'f'),
	SCRAMBLE(8, 'a'), SCRAMBLE(9, 'u'), SCRAMBLE(10, 'l'), SCRAMBLE(11, 't'),
	SCRAMBLE(12, '_'), SCRAMBLE(13, 'p'), SCRAMBLE(14, 'a'), SCRAMBLE(15, 's'),
	SCRAMBLE(16, 's'), SCRAMBLE(17, 'w'), SCRAMBLE(18, 'o'), SCRAMBLE(19, 'r'),
	SCRAMBLE(20, 'd'), SCRAMBLE(21, '\0')
};
static const char name[] = {		/* "Password" */
	SCRAMBLE(0, 'P'), SCRAMBLE(1, 'a'), SCRAMBLE(2, 's'), SCRAMBLE(3, 's'),
	SCRAMBLE(4, 'w'), SCRAMBLE(5, 'o'), SCRAMBLE(6, 'r'), SCRAMBLE(7, 'd'),
	SCRAMBLE(8, '\0')
};

static char namebuf[sizeof(name)];
static char autonamebuf[sizeof(autoname)];

/* the platform's default password (platform.c's, declared here until it is written) */
char	*platform_default_passwd __P((void));

/*
 * Unscramble the `len' bytes of `src' into `dst'.
 */
static char *
passwd_decode(src, dst, len)
	const char *src;
	char *dst;
	int len;
{
	int i;

	for (i = 0; i < len; i++)
		if (i & 1)
			dst[i] = src[i] ^ 0xaa;
		else
			dst[i] = src[i] ^ 0x55;
	return (dst);
}

/*
 * The password's name in the environment.
 */
char *
passwd_name()
{
	return (passwd_decode(name, namebuf, sizeof(namebuf)));
}

/*
 * The name of the variable that says whether a missing password defaults to the platform's.
 */
char *
passwd_auto_name()
{
	return (passwd_decode(autoname, autonamebuf, sizeof(autonamebuf)));
}

/*
 * Remove the password: 0, or -1.
 */
int
passwd_clear()
{
	int error;

	if ((error = setenv_readonly(passwd_name(), NULL, 0)) < 0)
		return (-1);
	return (error);
}

/*
 * Keep `hash' (a password's, from passwd_hash()) as the password: 0, or -1.
 */
int
passwd_set(hash)
	const char *hash;
{
	int error;

	if ((error = setenv_readonly(passwd_name(), hash, PASSWD_HASHLEN)) < 0)
		return (-1);
	return (error);
}

/*
 * The SHA-1 of `salt' (if not NULL) and `passwd', in hexadecimal, in `hash'
 * (PASSWD_HASHLEN bytes).
 */
int
passwd_hash(hash, passwd, salt)
	char *hash;
	const char *passwd, *salt;
{
	SHA1_CTX ctx;
	u_char digest[20];
	char *p;
	int i;

	SHA1Init(&ctx);
	if (salt != NULL)
		SHA1Update(&ctx, (const u_char *)salt, strlen(salt));
	SHA1Update(&ctx, (const u_char *)passwd, strlen(passwd));
	SHA1Final(digest, &ctx);

	p = hash;
	for (i = 0; i < sizeof(digest); i++) {
		char hex[] = "0123456789abcdef";

		*p++ = hex[digest[i] >> 4];
		*p++ = hex[digest[i] & 0xf];
	}
	hash[40] = '\0';
	return (0);
}

/*
 * passwd_hash() of `passwd' when its length is right: 0, PASSWD_ESHORT or PASSWD_ELONG.
 */
static int
passwd_make(hash, passwd)
	char *hash;
	const char *passwd;
{
	size_t len;

	len = strlen(passwd);
	if (len > PASSWD_MAX)
		return (PASSWD_ELONG);
	if (len < PASSWD_MIN)
		return (PASSWD_ESHORT);
	return (passwd_hash(hash, passwd, NULL));
}

/*
 * The password's hash in `hash' (PASSWD_HASHLEN bytes): the one kept, else the platform's
 * default password's unless auto_default_password is "off". 0, or -1.
 */
#line 298
int
passwd_get(hash)
	char *hash;
{
	char autodefault[4];
	int error;

	if (getenv(passwd_name(), hash, PASSWD_HASHLEN) > 0)
		return (0);
	if (getenv(passwd_auto_name(), autodefault, sizeof(autodefault)) > 0 &&
	    strcmp(autodefault, "off") == 0)
		return (-1);
	if ((error = passwd_make(hash, platform_default_passwd())) >= 0)
		return (0);
	if (error == PASSWD_ESHORT)
		NBL_ERR("default %s is too short\n", passwd_name());
	else if (error == PASSWD_ELONG)
		NBL_ERR("default %s is too long\n", passwd_name());
	return (-1);
}

/*
 * Read a password from the console, after `prompt' (NULL: the password's name), without
 * echoing it, and put its hash in `hash': 0, PASSWD_EABORT (^C) or PASSWD_ESHORT.
 */
int
passwd_input(hash, prompt)
	char *hash;
	const char *prompt;
{
	char passwd[PASSWD_MAX + 1], *p;
	int c;

	if (prompt != NULL)
		printf("%s", prompt);
	else
		printf("%s: ", passwd_name());

	/* each character but the line's end goes on with the next */
	p = passwd;
	for (;;) {
		c = getchar() & 0x7f;
		switch (c) {
		case '\n':
		case '\r':
			*p = '\0';
			putchar('\n');
			if (strlen(passwd) < PASSWD_MIN)
				return (PASSWD_ESHORT);
			break;
		case '\b':
		case '\177':
			if (p > passwd)
				p--;
			continue;
		case '\003':	/* ^C */
			memset(passwd, 0, sizeof(passwd));
			putchar('\n');
			return (PASSWD_EABORT);
		case '\033':
			continue;
		default:
			if (p < &passwd[sizeof(passwd) - 1])
				*p++ = c;
			continue;
		}
		break;
	}
	passwd_hash(hash, passwd, NULL);
	memset(passwd, 0, sizeof(passwd));
	return (0);
}

/*
 * Ask for the password until it is given (five tries, five seconds apart): 0, -1 when there
 * is none, or PASSWD_EFAIL.
 */
int
passwd_check()
{
	char kept[PASSWD_HASHLEN], entered[PASSWD_HASHLEN];
	int tries, i;

	if (passwd_get(kept) < 0)
		return (-1);
	for (tries = 0; tries < 5; tries++) {
		if (passwd_input(entered, NULL) == 0 && strcmp(entered, kept) == 0)
			return (0);
		for (i = 0; i < 5000; i++)
			udelay(1000);
	}
	return (PASSWD_EFAIL);
}
