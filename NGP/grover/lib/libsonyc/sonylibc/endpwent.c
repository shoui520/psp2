/*
 * endpwent(), setpwent(): the password file as a stream, closed and opened or rewound.
 * It is opened for update where that is allowed.
 */

#include <sys/types.h>

#include <stdio.h>

void endpwent(void);
void setpwent(void);

static FILE *passwd_stream;

void
setpwent(void)
{

	if (passwd_stream != NULL) {
		rewind(passwd_stream);
		return;
	}
	passwd_stream = fopen("/etc/passwd", "r+");
	if (passwd_stream == NULL)
		passwd_stream = fopen("/etc/passwd", "r");
}

void
endpwent(void)
{

	if (passwd_stream != NULL) {
		fclose(passwd_stream);
		passwd_stream = NULL;
	}
}
