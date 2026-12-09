/*
 * umount(): umount2() without flags.
 */

int umount(const char *);
int umount2(const char *, int);

int
umount(const char *file)
{

	return umount2(file, 0);
}
