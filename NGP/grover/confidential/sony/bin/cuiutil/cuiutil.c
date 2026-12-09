/*
 * cuiutil - CP update images (cui.h) looked at and decrypted
 *
 *	cuiutil info -i <cui file>
 *	cuiutil decrypt -k <public key file> -i <cui file> [-o <data file>]
 *
 * The public key file is the RSA modulus, 256 bytes. Exits with 0, 1 for a wrong command
 * line or image, 2 for a failure, or 3 for an image whose digest does not match.
 */
#include <stdio.h>
#include <string.h>

#include "cuiutil.h"

static struct cuiutil_command *cuiutil_commands[] = {
	&info_command,
	&decrypt_command,
	NULL
};

int
main(int argc, char **argv)
{
	struct cuiutil_command **command;
	int ret;

	if (argc < 2) {
		printf("usage: cuiutil <command> [arg...]\n");
		for (command = cuiutil_commands; *command != NULL; command++)
			printf("    cuiutil %s %s\n", (*command)->name, (*command)->usage);
		return CUIUTIL_ERR_USAGE;
	}
	ret = CUIUTIL_ERR_USAGE;
	for (command = cuiutil_commands; *command != NULL; command++) {
		if (strcmp(argv[1], (*command)->name) == 0) {
			ret = (*command)->func(argc - 1, argv + 1);
			break;
		}
	}
	if (ret != 0)
		fprintf(stderr, "error %d\n", ret);
	return ret;
}
