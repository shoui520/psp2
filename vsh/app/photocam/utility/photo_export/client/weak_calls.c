/*
 * weak_calls.c: two forwarding functions linked between SNC's i64mod and i64div objects:
 * each calls a function that is not linked in (a weak reference, zero) with a trailing
 * flag, and returns 9 when it is absent.  Nothing calls them.  The original has no name or
 * debug record for the object or the callee; the names are ours.
 */

extern int sceUnlinkedForward(int first, int second, int third, int flag) __attribute__((weak));
extern int sceUnlinkedForward2(int first, int second, int third, int flag) __attribute__((weak));

int photoExportForwardOff(int first, int second, int third)
{
	if (sceUnlinkedForward == 0)
		return 9;
	return sceUnlinkedForward(first, second, third, 0);
}

int photoExportForwardOn(int first, int second, int third)
{
	if (sceUnlinkedForward2 == 0)
		return 9;
	return sceUnlinkedForward2(first, second, third, 1);
}
