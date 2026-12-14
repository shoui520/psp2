/*
 * getrpcbynumber_r() with the GNU C library's interface, on the text of /etc/rpc: the file
 * is read a character at a time into a line, the line's words are counted and cut, and the
 * entry is made in the caller's buffer, the alias pointer list first and the strings one
 * byte after its end marker. 0 with the entry, 1 without.
 *
 * As the library has it: the characters read count against the buffer's size, a character
 * 0xff ends the file, a line without a blank leaves the word count of the line before, and
 * a line is not held to its 1024 bytes.
 */

#include <sys/types.h>

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <rpc/rpc.h>

#define RPC_FILE	"/etc/rpc"
#define RPC_LINE	1024
#define RPC_MAXALIASES	35

int	getrpcbynumber_r(int, struct rpcent *, char *, size_t, struct rpcent **)
	    __attribute__((__weak__));

int
getrpcbynumber_r(int number, struct rpcent *result_buf, char *buf, size_t buflen,
    struct rpcent **result)
{
	char line[RPC_LINE];
	char **aliases;
	char *cp;
	char *p;
	char *word;
	FILE *fp;
	size_t left;
	size_t len;
	int pos;
	unsigned short count;
	unsigned char c;

	if (buflen == 0) {
		errno = EINVAL;
		return 1;
	}
	fp = fopen(RPC_FILE, "r");
	if (fp == NULL)
		return 1;

	left = buflen;
	pos = 0;
	count = 1;
	while ((c = fgetc(fp)) != (unsigned char)EOF && --left != 0) {
		line[pos] = c;
		if (c != '\n') {
			pos++;
			continue;
		}
		if (line[0] == '#') {
			memset(line, 0, sizeof(line));
			left = buflen;
			pos = 0;
			continue;
		}

		/* the name, the number and the aliases */
		for (p = strpbrk(line, " \t"); p != NULL; p = strpbrk(p, " \t")) {
			while (isspace((unsigned char)*p))
				p++;
			count++;
		}
		count -= 2;
		if (count > RPC_MAXALIASES)
			count = RPC_MAXALIASES;

		aliases = (char **)(void *)buf;
		result_buf->r_aliases = aliases;
		aliases[count + 1] = NULL;
		*strpbrk(line, "#\n") = '\0';
		p = strpbrk(line, " \t");
		if (p == NULL) {
			left = buflen;
			pos = 0;
			continue;
		}

		cp = (char *)(void *)&aliases[count + 1] + 1;
		*p++ = '\0';
		strcpy(cp, line);
		result_buf->r_name = cp;
		len = strlen(line);
		while (*p == ' ' || *p == '\t')
			p++;
		result_buf->r_number = atoi(p);

		p = strpbrk(p, " \t");
		if (p != NULL) {
			*p++ = '\0';
			cp += len + 1;
			while (p != NULL && *p != '\0') {
				if (*p == ' ' || *p == '\t') {
					p++;
					continue;
				}
				word = p;
				p = strpbrk(word, " \t");
				if (p != NULL)
					*p++ = '\0';
				if (aliases != NULL) {
					strcpy(cp, word);
					*aliases++ = cp;
					cp += strlen(word) + 1;
				}
			}
		}
		*aliases = NULL;

		if (result_buf->r_number == number) {
			fclose(fp);
			*result = result_buf;
			return 0;
		}
		memset(line, 0, sizeof(line));
		pos = 0;
		left = buflen;
		count = 1;
	}

	fclose(fp);
	if (left == 0)
		errno = ERANGE;
	return 1;
}
