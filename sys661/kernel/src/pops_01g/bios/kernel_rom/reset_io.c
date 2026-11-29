/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC0C830..0xBFC0C890)
 * Close all file descriptors and halt on fatal boot error.
 */

extern int close(int fd);
extern void _c0_1b(int arg);
extern void _a0_system_error_unbootable(int code);

void close_all_and_halt(int code)
{
	int i;

	for (i = 0; i < 16; i++)
		close(i);
	_c0_1b(0);
	_a0_system_error_unbootable(code);
}
