/*
 * innetgr() on the text of /etc/netgroup, without the name services: a line is a group's
 * name and its (host,user,domain) entries, and a field the caller does not ask for matches
 * every entry. What is found counts for the line, not for one entry: a host of one entry
 * and a user of another make a member. Groups named inside a group are not followed, and
 * the file is left open.
 */

#include <sys/types.h>

#include <errno.h>
#include <netgroup.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define NETGROUP_FILE	"/etc/netgroup"
#define NETGROUP_LINE	1024

static const char entry_end[] = ")";

static char	*remove_blanks(char *);

int
innetgr(const char *netgroup, const char *host, const char *user, const char *domain)
{
	char line[NETGROUP_LINE];
	bool host_match, user_match, domain_match;
	char *close_paren;
	char *entry;
	char *field;
	char *next;
	char *rest;
	FILE *fp;

	fp = fopen(NETGROUP_FILE, "r");
	if (fp == NULL) {
		errno = ENOENT;
		return 0;
	}

	user_match = false;
	host_match = false;
	domain_match = false;

	while (fgets(line, sizeof(line), fp) != NULL) {
		if (line[0] == '#')
			continue;
		if (line[0] == '/' && line[1] == '*')
			continue;

		close_paren = strchr(line, ')');
		if (close_paren == NULL || close_paren[1] == '\n')
			next = NULL;
		else
			next = close_paren + 1;

		entry = strchr(line, '(');
		if (strcmp(strtok(line, " \t"), netgroup) != 0)
			continue;
		if (entry == NULL)
			continue;

		for (;;) {
			field = strtok(entry, ",");
			if (*field == '(')
				field++;
			if (field != NULL) {
				if (((host != NULL) & !host_match &&
				    strcmp(remove_blanks(field), host) == 0) || host == NULL)
					host_match = true;
			}

			field = strtok(NULL, ",");
			if (field != NULL) {
				if (((user != NULL) & !user_match &&
				    strcmp(remove_blanks(field), user) == 0) || user == NULL)
					user_match = true;
			}

			field = strtok(NULL, entry_end);
			if (field != NULL) {
				if (((domain != NULL) & !domain_match &&
				    strcmp(remove_blanks(field), domain) == 0) || domain == NULL)
					domain_match = true;
			}

			if ((host_match & user_match) && domain_match)
				return 1;

			if (next == NULL)
				break;

			/* the next entry begins after this one's parenthesis */
			close_paren = strchr(next, ')');
			rest = close_paren != NULL ? close_paren + 1 : next;
			field = strtok(next, ")");
			if (field == entry)
				break;
			next = rest;
			if (field == NULL)
				break;
			entry = field;
		}
	}

	return 0;
}

/* Take the spaces and tabs out of a string, in place. */
static char *
remove_blanks(char *s)
{
	char copy[NETGROUP_LINE];
	char *cp;
	int len;

	strcpy(copy, s);
	len = 0;
	cp = copy;
	while (*cp != '\0') {
		if (*cp == ' ' || *cp == '\t')
			cp++;
		else
			s[len++] = *cp++;
	}
	s[len] = '\0';
	return s;
}
