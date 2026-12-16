/*
 * Vita-specific protobuf helper present in Sony's Gaikai build
 * (replaces POSIX close_no_eintr in zero_copy_stream_impl.cc).
 */

#include <stdio.h>
#include <google/protobuf/stubs/common.h>

struct ProtobufFileHandle {
	int fd;
	void *fp;
};

int close_no_eintr(int fd, ProtobufFileHandle *handle)
{
	(void)fd;
	if (handle->fp != NULL) {
		fclose(reinterpret_cast<FILE *>(handle->fp));
		handle->fd = 0;
		handle->fp = NULL;
	}
	return 0;
}

struct ProtobufLibraryShutdown {
	~ProtobufLibraryShutdown();
};

ProtobufLibraryShutdown::~ProtobufLibraryShutdown()
{
	google::protobuf::ShutdownProtobufLibrary();
}
