/*
 * The stream library's transports: the I/O plugins registered by URL scheme (names ours).
 */
#include "ls_globals.h"

/* An I/O plugin registered for a URL scheme. */
struct LsIoNode : LsListNode {
	const LsHttpPlugin *plugin;
};

int lsIoAbort(LsIoNode *io, LsHttpHandle *handle)
{
	return io->plugin->abort(handle);
}
