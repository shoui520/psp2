/*
 * exec.c - exec: execute the image loaded, with its initrd and the boot options
 */
#include <sys/types.h>

#include "stand.h"
#include "cmd.h"
#include "nbl.h"

int
exec_linux(void)
{

	if (initrd[0] != '\0')
		initrd_load(initrd);
	return (invoke_linux(boot_option, boottimeout));
}

int
shell_exec(int argc, char **argv)
{

	get_boot_option(&argc, argv);
	return (exec_linux());
}
