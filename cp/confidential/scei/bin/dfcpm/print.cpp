/*
 * dfcpm's console: formatted output, a hex dump, a line of input. What is printed goes to the
 * hook as well, when one is set.
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "os.h"
#include "print.h"

#define DUMP_COLUMNS	16

static void (*print_hook)(const char *string, int length);

/* writes a string out: its length */
static inline int
print_puts(const char *string)
{
	int length;

	length = strlen(string);
	os_puts(string, length);
	return length;
}

void
print_set_hook(void (*hook)(const char *string, int length))
{
	print_hook = hook;
}

int
print_init(const char *name, int size)
{
	return 0;
}

/*
 * `size' bytes at base + offset, 16 a line with their text, each line after `prefix'.
 */
void
print_dump(const char *prefix, const unsigned char *base, int size, int offset)
{
	const unsigned char *bytes;
	char text[DUMP_COLUMNS + 1];
	int i, column;

	if (size > 0) {
		bytes = base + offset;
		text[DUMP_COLUMNS] = '\0';
		for (i = 0; i < size; ) {
			if (i % DUMP_COLUMNS == 0) {
				if (prefix != NULL)
					print(1, prefix);
				print(1, "%08x: ", offset + i);
			}
			print(1, "%02x ", bytes[i]);
			text[i % DUMP_COLUMNS] =
			    (bytes[i] >= ' ' && bytes[i] <= 0x7f) ? bytes[i] : '.';
			i++;
			if (i % DUMP_COLUMNS == 0)
				print(1, "%s\n", text);
		}
		if (i % DUMP_COLUMNS != 0) {
			column = DUMP_COLUMNS - size % DUMP_COLUMNS;
			for (i = 0; i < column; i++)
				print(1, "   ");
			text[size % DUMP_COLUMNS] = '\0';
			print(1, "%s\n", text);
		}
	}
}

void
print(int level, const char *format, ...)
{
	char *string;
	va_list ap;
	int length;

	va_start(ap, format);
	if (vasprintf(&string, format, ap) != -1) {
		length = print_puts(string);
		if (print_hook != NULL)
			print_hook(string, length);
		free(string);
	}
	va_end(ap);
}

int
print_gets(char *line, unsigned int size)
{
	return os_gets(line, size);
}
