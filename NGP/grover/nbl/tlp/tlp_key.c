/*
 * tlp_key.c - a folder's key file, "authentication.key": the sum of the HMAC-SHA1 of each of
 * the folder's files (its name, its length and its first 32 KiB as stored) under a key and
 * the ID of the folder's device, scrambled. The folder's programs run only where the file is
 * the one this target would write (tlp_if.c's verify_key_file()).
 */
#include <sys/param.h>
#include <sys/stat.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "dkio.h"
#include "hmac.h"
#include "tlp.h"

#ifdef TLP_DEBUG
#define	TLP_DPRINTF(x)		printf x
#else
#define	TLP_DPRINTF(x)
#endif

#define	KEY_DIGEST_SIZE		20		/* SHA-1's, summed as words */
#define	KEY_DIGEST_WORDS	(KEY_DIGEST_SIZE / sizeof(u_int))
#define	KEY_HMAC_KEY_MAX	64		/* the key and the device's ID */
#define	KEY_FILE_HEAD		0x8000		/* what of a file counts */
#define	KEY_PATH_MAX		128

#define	KEY_SEED		0xdeadbeaf
#define	KEY_SCRAMBLE(x)		((x) * 1103515245 + 12345)

/* the key file's name without its suffix, each character under a mask */
#define	KEY_NAME_LEN		15
#define	KEY_NAME_EVEN		0x55
#define	KEY_NAME_ODD		(~KEY_NAME_EVEN)

static const char key_file_scrambled_name[KEY_NAME_LEN];

static const char	*key_file_name __P((void));
static int	key_file_digest __P((u_int *, const char *, const u_char *, int));

static const char *
key_file_name()
{
	static char name[KEY_NAME_LEN + 1];
	const char *scrambled;
	char *p;
	int c, i;

	scrambled = key_file_scrambled_name;
	p = name;
	for (i = 0; i < KEY_NAME_LEN; i++) {
		if (i & 1)
			c = *scrambled ^ KEY_NAME_ODD;
		else
			c = *scrambled ^ KEY_NAME_EVEN;
		*p = c;
		scrambled++;
		p++;
	}
	return (name);
}

/*
 * The digest the key file of `dir' holds under `key'. The HMAC's key is `key' and the ID of
 * the device the folder is on (the part of `dir' before its colon).
 */
static int
key_file_digest(digest, dir, key, keylen)
	u_int *digest;
	const char *dir;
	const u_char *key;
	int keylen;
{
	struct stat sb;
	u_char hmac_key[KEY_HMAC_KEY_MAX];
	char key_name[KEY_PATH_MAX], name[KEY_PATH_MAX];
	u_int mac[KEY_DIGEST_WORDS];
	u_char *id;
	u_int seed, size;
	int dfd, fd, i, len, n, resid, ret;

	memcpy(hmac_key, key, keylen);
	id = hmac_key + keylen;
	{
		char path[KEY_PATH_MAX], device[KEY_PATH_MAX];
		struct dkbuf db;
		const char *s;
		char *p;

		for (s = dir, p = device; *s != '\0' && *s != ':'; s++)
			*p++ = *s;
		*p = '\0';
		if (*s != ':')
			return (TLP_ERR_IO);
		snprintf(path, sizeof(path), "%s::", device);
		if ((fd = open(path, F_READ)) < 0)
			return (TLP_ERR_IO);
		db.db_buf = id;
		db.db_len = sizeof(hmac_key) - keylen;
		ret = ioctl(fd, DIOCGDEVID, (char *)&db) < 0 ? TLP_ERR_IO : 0;
		if (close(fd) < 0)
			ret = TLP_ERR_IO;
		len = ret < 0 ? ret : db.db_len;
	}
	if (len < 0)
		return (len);
	len += keylen;
	snprintf(key_name, sizeof(key_name), "%s%s%s", key_file_name(), ".k", "ey");
	if ((dfd = opendir(dir)) < 0)
		return (TLP_ERR_IO);
	memset(digest, 0, KEY_DIGEST_SIZE);
	ret = 0;
	while (readdir(dfd, name, &sb) == 0) {
		struct hmac_ctx ctx;
		char path[KEY_PATH_MAX];
		off_t length;

		if ((sb.st_mode & S_IFMT) != S_IFREG || strcmp(name, key_name) == 0)
			continue;
		length = sb.st_size;
		snprintf(path, sizeof(path), "%s%s", dir, name);
		if (hmac_init(&ctx, HMAC_SHA1, hmac_key, len) < 0 ||
		    hmac_update(&ctx, name, strlen(name)) < 0) {
			ret = TLP_ERR_VERIFY;
			break;
		}
		size = length;
		if (hmac_update(&ctx, &size, sizeof(size)) < 0) {
			ret = TLP_ERR_VERIFY;
			break;
		}
		/* the head of the file, as stored */
		if ((fd = open(path, F_READ | F_NOINFLATE)) < 0) {
			ret = TLP_ERR_IO;
			break;
		}
		resid = KEY_FILE_HEAD;
		for (;;) {
			u_char block[1024];

			n = read(fd, block, resid < (int)sizeof(block) ? resid : sizeof(block));
			resid -= n;
			if (n < 0) {
				ret = TLP_ERR_IO;
				break;
			}
			if (n == 0) {
				ret = 0;
				break;
			}
			if (hmac_update(&ctx, block, n) < 0) {
				ret = TLP_ERR_VERIFY;
				break;
			}
			if (resid <= 0) {
				ret = 0;
				break;
			}
		}
		if (close(fd) < 0) {
			ret = TLP_ERR_IO;
			break;
		}
		if (ret < 0)
			break;
		if (hmac_final(&ctx, (u_char *)mac) < 0) {
			ret = TLP_ERR_VERIFY;
			break;
		}
		for (i = 0; i < KEY_DIGEST_WORDS; i++)
			TLP_DPRINTF(("%08x", mac[i]));
		for (i = 0; i < KEY_DIGEST_WORDS; i++)
			digest[i] += mac[i];
	}
	if (closedir(dfd) < 0)
		return (TLP_ERR_IO);
	if (ret < 0)
		return (ret);
	seed = KEY_SEED;
	for (i = 0; i < KEY_DIGEST_WORDS; i++)
		seed += digest[i];
	for (i = 0; i < KEY_DIGEST_WORDS; i++) {
		seed = KEY_SCRAMBLE(seed);
		digest[i] ^= seed;
	}
	for (i = 0; i < KEY_DIGEST_WORDS; i++)
		TLP_DPRINTF(("%08x", digest[i]));
	return (0);
}

/* the key file of `dir' written for `key' */
int
write_key_file(dir, key, keylen)
	const char *dir;
	const u_char *key;
	int keylen;
{
	u_int digest[KEY_DIGEST_WORDS];
	char path[KEY_PATH_MAX];
	int fd, ret;

	if (dir == NULL || key == NULL)
		return (TLP_ERR_INVAL);
	if ((ret = key_file_digest(digest, dir, key, keylen)) < 0)
		return (ret);
	snprintf(path, sizeof(path), "%s%s%s%s", dir, key_file_name(), ".k", "ey");
	if ((fd = open(path, F_WRITE | F_NOINFLATE)) < 0)
		return (TLP_ERR_IO);
	ret = write(fd, digest, sizeof(digest)) != sizeof(digest) ? TLP_ERR_IO : 0;
	if (close(fd) < 0)
		return (TLP_ERR_IO);
	if (ret < 0)
		return (ret);
	return (0);
}

/* the key file of `dir' is the one `key' gives */
int
check_key_file(dir, key, keylen)
	const char *dir;
	const u_char *key;
	int keylen;
{
	u_int digest[KEY_DIGEST_WORDS];
	u_char stored[KEY_DIGEST_SIZE];
	char path[KEY_PATH_MAX];
	int fd, ret;

	if (dir == NULL || key == NULL)
		return (TLP_ERR_INVAL);
	if ((ret = key_file_digest(digest, dir, key, keylen)) < 0)
		return (ret);
	snprintf(path, sizeof(path), "%s%s%s%s", dir, key_file_name(), ".k", "ey");
	if ((fd = open(path, F_READ | F_NOINFLATE)) < 0)
		return (TLP_ERR_IO);
	ret = read(fd, stored, sizeof(stored)) != sizeof(stored) ? TLP_ERR_IO : 0;
	if (close(fd) < 0)
		return (TLP_ERR_IO);
	if (ret < 0)
		return (ret);
	if (memcmp(digest, stored, sizeof(stored)) != 0)
		return (TLP_ERR_VERIFY);
	return (0);
}

#define	E(c)			(char)((c) ^ KEY_NAME_EVEN)
#define	O(c)			(char)((c) ^ KEY_NAME_ODD)

/* after its use, so that the compiler knows none of its characters there */
static const char key_file_scrambled_name[KEY_NAME_LEN] = {
	E('a'), O('u'), E('t'), O('h'), E('e'), O('n'), E('t'), O('i'),
	E('c'), O('a'), E('t'), O('i'), E('o'), O('n'), E('\0')
};
