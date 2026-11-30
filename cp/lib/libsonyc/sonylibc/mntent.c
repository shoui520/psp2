/*
 * The table of mounted file systems: setmntent(), getmntent(), endmntent() and
 * hasmntopt(). An entry is one line of six fields with blanks between them; getmntent()
 * cuts the line where it lies, in the one buffer the library has for it.
 */

#include "namespace.h"

#include <sys/types.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "reentrant.h"
#include "local.h"

#include "sys/mntent.h"

#define MNT_LINE_SIZE	4096

/* glibc's mark of a stream whose caller does the locking */
#define _IO_USER_LOCK	0x8000

void	stream_set_user_lock(FILE *) __attribute__((__visibility__("hidden")));

FILE *
setmntent(const char *filename, const char *mode)
{
	FILE *stream;

	if (filename == NULL)
		return NULL;
	stream = fopen(filename, mode);
	if (stream == NULL)
		return NULL;
	stream_set_user_lock(stream);
	return stream;
}

struct mntent *
getmntent(FILE *stream)
{
	static struct mntent entry;
	static struct mntent *mnt;
	static char line[MNT_LINE_SIZE];
	char *field;
	char *last;
	char *end;

	if (stream == NULL)
		return NULL;

	FLOCKFILE(stream);

	do {
		if (fgets(line, MNT_LINE_SIZE, stream) == NULL) {
			FUNLOCKFILE(stream);
			return NULL;
		}
		field = line + strspn(line, " \t");
	} while (*field == '\0' || *field == '#');

	end = strchr(field, '\n');
	if (end != NULL)
		*end = '\0';

	mnt = &entry;
	field = strtok_r(field, " \t", &last);
	if (field != NULL)
		mnt->mnt_fsname = field;
	else
		mnt->mnt_fsname = " ";
	last += strspn(last, " \t");
	field = strtok_r(NULL, " \t", &last);
	if (field != NULL)
		mnt->mnt_dir = field;
	else
		mnt->mnt_dir = "";
	last += strspn(last, " \t");
	field = strtok_r(NULL, " \t", &last);
	if (field != NULL)
		mnt->mnt_type = field;
	else
		mnt->mnt_type = "";
	last += strspn(last, " \t");
	field = strtok_r(NULL, " \t", &last);
	if (field != NULL)
		mnt->mnt_opts = field;
	else
		mnt->mnt_opts = " ";
	last += strspn(last, " \t");
	field = strtok_r(NULL, " \t", &last);
	mnt->mnt_freq = atoi(field);
	field = strtok_r(NULL, " \n", &last);
	mnt->mnt_passno = atoi(field);

	FUNLOCKFILE(stream);
	return mnt;
}

int
endmntent(FILE *stream)
{

	if (stream != NULL)
		fclose(stream);
	return 1;
}

/*
 * Where an option is among an entry's options, or NULL: at their start, or after a comma
 * and before a comma, a '=' or their end.
 */
char *
hasmntopt(const struct mntent *mnt, const char *opt)
{
	char *rest = mnt->mnt_opts;
	size_t optlen = strlen(opt);
	char *found;

	found = strstr(rest, opt);
	if (found == NULL)
		return found;
	do {
		if (rest == found)
			return found;
		if (found[-1] == ',' && (found[optlen] == '=' ||
		    found[optlen] == ',' || found[optlen] == '\0'))
			return found;
		rest = strchr(rest, ',') + 1;
		found = strstr(rest, opt);
	} while (found != NULL);
	return found;
}

void
stream_set_user_lock(FILE *stream)
{

	if (!(stream->_flags & _IO_USER_LOCK))
		stream->_flags |= _IO_USER_LOCK;
}
