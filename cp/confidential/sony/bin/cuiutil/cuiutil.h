/*
 * cuiutil.h - cuiutil's commands and exit codes
 */
#ifndef CUIUTIL_H
#define CUIUTIL_H

#define CUIUTIL_ERR_USAGE	1	/* the command line, or the image's header */
#define CUIUTIL_ERR_FAILED	2
#define CUIUTIL_ERR_DIGEST	3

struct cuiutil_command {
	const char *name;
	int (*func)(int argc, char **argv);
	const char *usage;
};

extern struct cuiutil_command info_command;
extern struct cuiutil_command decrypt_command;

#endif /* CUIUTIL_H */
