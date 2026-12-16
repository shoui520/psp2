#include <manx/FontData.h>
#include <kernel.h>

namespace Manx {
namespace FontStream {

struct StreamContext {
	SceUID fd;
	unsigned int offset;
	unsigned int size;
};

Handle create()
{
	StreamContext *ctx = new StreamContext;
	if (ctx != 0) {
		ctx->fd = -1;
		ctx->offset = 0;
		ctx->size = 0;
	}
	return ctx;
}

void destroy(Handle handle)
{
	delete static_cast<StreamContext *>(handle);
}

int open(const char *path, Handle handle)
{
	if (handle == 0)
		return -1;

	SceIoStat st;
	if (sceIoGetstat(path, &st) != 0)
		return -1;
	if (st.st_size >= 0xffffffffLL)
		return -1;

	SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fd <= 0)
		return -1;

	StreamContext *ctx = static_cast<StreamContext *>(handle);
	ctx->fd = fd;
	ctx->offset = 0;
	ctx->size = (unsigned int)st.st_size;
	return 0;
}

unsigned int size(Handle handle)
{
	if (handle == 0)
		return 0;
	return static_cast<StreamContext *>(handle)->size;
}

int close(Handle handle)
{
	if (handle != 0) {
		StreamContext *ctx = static_cast<StreamContext *>(handle);
		if (ctx->fd != -1)
			sceIoClose(ctx->fd);
		ctx->fd = -1;
		ctx->offset = 0;
		ctx->size = 0;
	}
	return 0;
}

unsigned int seek(unsigned int offset, Handle handle)
{
	if (handle == 0)
		return 0;
	StreamContext *ctx = static_cast<StreamContext *>(handle);
	if (ctx->fd == -1)
		return 0;
	unsigned int target = ctx->size;
	if (offset < target)
		target = offset;
	ctx->offset = target;
	return target;
}

int read(void *buffer, unsigned int count, Handle handle)
{
	if (handle == 0)
		return 0;
	StreamContext *ctx = static_cast<StreamContext *>(handle);
	if (ctx->fd == -1)
		return 0;
	return sceIoPread(ctx->fd, buffer, count, (SceOff)ctx->offset);
}

} // namespace FontStream
} // namespace Manx
