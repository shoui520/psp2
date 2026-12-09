/*
 * cuiutil info - a CP update image's header printed
 */
#include <sys/types.h>
#include <ctype.h>
#include <stdio.h>
#include <unistd.h>

#include "cui.h"
#include "cuiutil.h"

static int cuiutil_info(int argc, char **argv);

struct cuiutil_command info_command = {
	"info", cuiutil_info, "-i <cui file>"
};

/* a version's four bytes, as text in `buf' */
static char *
version_string(char *buf, size_t size, u_int32_t version)
{
	snprintf(buf, size, "%u.%u.%u.%u", version >> 24, (version >> 16) & 0xff,
		 (version >> 8) & 0xff, version & 0xff);
	return buf;
}

static int
cuiutil_info(int argc, char **argv)
{
	char text[32];
	struct cui_header header;
	int magic[4];
	const char *file;
	FILE *fp;
	int c, i, ret;

	file = NULL;
	while ((c = getopt(argc, argv, ":i:")) != -1) {
		switch (c) {
		case 'i':
			file = optarg;
			break;
		case ':':
		case '?':
			return CUIUTIL_ERR_USAGE;
		}
	}
	if (file == NULL)
		return CUIUTIL_ERR_USAGE;

	fp = fopen(file, "r");
	if (fp == NULL)
		return CUIUTIL_ERR_FAILED;
	if (fread(&header, sizeof(header), 1, fp) != 1)
		ret = -1;
	else
		ret = 0;
	if (fclose(fp) != 0 || ret < 0)
		return CUIUTIL_ERR_FAILED;

	/* the magic's characters, the first in its top byte */
	for (i = 0; i < 4; i++) {
		c = (header.magic >> (i * 8)) & 0xff;
		if (!isprint(c))
			c = '?';
		magic[i] = c;
	}
	snprintf(text, sizeof(text), "%c%c%c%c", magic[3], magic[2], magic[1], magic[0]);
	printf("magic       : %-15s (0x%08x)\n", text, header.magic);
	printf("cp version  : %-15s (0x%08x)\n",
	       version_string(text, sizeof(text), header.cp_version), header.cp_version);
	printf("fmt version : %-15s (0x%08x)\n",
	       version_string(text, sizeof(text), header.format_version),
	       header.format_version);
	printf("size        : %-15u (0x%08x)\n", header.size, header.size);
	printf("data offset : %-15u (0x%08x)\n", header.data_offset, header.data_offset);
	printf("data size   : %-15u (0x%08x)\n", header.data_size, header.data_size);
	return 0;
}
