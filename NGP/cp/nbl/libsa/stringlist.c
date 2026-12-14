#include <sys/param.h>
#include <lib/libkern/libkern.h>
#include <stringlist.h>

#include "stand.h"

/*
 * NetBSD's string list (<stringlist.h>) without a heap: one list at a time, of at most
 * SL_MAX - 1 strings, which the list does not own.
 */
#define	SL_MAX	256

static int inuse;			/* the list is taken */
static StringList list;
static char *strings[SL_MAX];

/*
 * Take the list: it, or NULL when it is taken.
 */
StringList *
sl_init()
{
	if (inuse == 1)
		return (NULL);
	inuse = 1;
	list.sl_cur = 0;
	list.sl_max = SL_MAX;
	list.sl_str = strings;
	return (&list);
}

/*
 * Add `name' to `sl': 0, or -1 when it is full.
 */
int
sl_add(sl, name)
	StringList *sl;
	char *name;
{
	if (name == NULL || !inuse)
		return (-1);
	if (sl->sl_cur == sl->sl_max - 1)
		return (-1);
	sl->sl_str[sl->sl_cur++] = name;
	return (0);
}

/*
 * The string of `sl' that is `name', or NULL.
 */
char *
sl_find(sl, name)
	StringList *sl;
	char *name;
{
	size_t i;

	if (sl == NULL || name == NULL || !inuse)
		return (NULL);
	for (i = 0; i < sl->sl_cur; i++)
		if (strcmp(sl->sl_str[i], name) == 0)
			return (sl->sl_str[i]);
	return (NULL);
}

/*
 * Give the list back. Its strings are not the list's to free (`all').
 */
void
sl_free(sl, all)
	StringList *sl;
	int all;
{
	if (sl == NULL || !inuse)
		return;
	if (sl->sl_str != NULL && all)
		printf("Cannot free list members.\n");
	else
		inuse = 0;
}
