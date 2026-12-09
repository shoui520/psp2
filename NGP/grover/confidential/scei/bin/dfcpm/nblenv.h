/*
 * The boot loader's variables, read and written with the nblenv program.
 */

#ifndef NBLENV_H
#define NBLENV_H

#define NBLENV_PROGRAM		"/confidential/sony/bin/nblenv"
#define NBLENV_LINE_SIZE	512

int nblenv_exec(char *program, char *arguments, char *output, int size, int *length);
int nblenv_set(const char *name, const char *value);
int nblenv_get(const char *name, char *value, int size);
int nblenv_get_hex(const char *name);
int nblenv_set_hex(const char *name, unsigned int value);

#endif /* NBLENV_H */
