/*
 * The user side of SceVshBridge's secure-module calls, as the stub library links them into a
 * module (the library's and the file's names ours).
 */
#include <stddef.h>
#include <scetypes.h>
#include <vshbridge/vshbridge.h>

int _vshSblSsGenerateAppKey(const void *src, void *key);

int vshSblSsGenerateAppKey(const void *src, void *key)
{
	return _vshSblSsGenerateAppKey(src, key);
}
