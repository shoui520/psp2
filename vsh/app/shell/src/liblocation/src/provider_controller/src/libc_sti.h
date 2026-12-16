#ifndef LIBLOCATION_LIBC_STI_H
#define LIBLOCATION_LIBC_STI_H

#include <algorithm>

#if defined(__cplusplus)
namespace {
struct LibcStaticInit {
	LibcStaticInit() {}
};
static LibcStaticInit s_libcStaticInit;
}
#endif

#endif /* LIBLOCATION_LIBC_STI_H */
