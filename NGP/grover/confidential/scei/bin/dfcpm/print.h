/*
 * dfcpm's console: formatted output, a hex dump, a line of input.
 */

#ifndef PRINT_H
#define PRINT_H

void print_dump(const char *prefix, const unsigned char *base, int size, int offset);
void print(int level, const char *format, ...);
int print_gets(char *line, unsigned int size);
int print_init(const char *name, int size);
void print_set_hook(void (*hook)(const char *string, int length));

#endif /* PRINT_H */
