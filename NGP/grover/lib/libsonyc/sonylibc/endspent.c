/*
 * endspent(), setspent(): the shadow password file as a stream, closed and opened or rewound.
 * It is opened for update where that is allowed.
 */

#include <sys/types.h>

#include <stdio.h>

void endspent(void);
void setspent(void);

static FILE *shadow_stream;

void
setspent(void)
{

	if (shadow_stream != NULL) {
		rewind(shadow_stream);
		return;
	}
	shadow_stream = fopen("/etc/shadow", "r+");
	if (shadow_stream == NULL)
		shadow_stream = fopen("/etc/shadow", "r");
}

void
endspent(void)
{

	if (shadow_stream != NULL) {
		fclose(shadow_stream);
		shadow_stream = NULL;
	}
}
