/*
 * Self-contained Itanium C++ ABI RTTI and exception runtime for Welcome Park (wp/).
 */
#include <stddef.h>
#include <stdint.h>

extern "C" {
extern void *malloc(size_t size);
extern void free(void *ptr);
extern void abort(void);
}

namespace std {
class type_info {
public:
	virtual ~type_info();
	const char *name() const { return typeName; }
	bool operator==(const type_info &other) const { return this == &other || typeName == other.typeName; }
	bool operator!=(const type_info &other) const { return !(*this == other); }
protected:
	explicit type_info(const char *nm) : typeName(nm) {}
	const char *typeName;
private:
	type_info(const type_info &);
	type_info &operator=(const type_info &);
};

type_info::~type_info() {}
} /* namespace std */

namespace __cxxabiv1 {

class __class_type_info : public std::type_info {
public:
	explicit __class_type_info(const char *nm) : std::type_info(nm) {}
	virtual ~__class_type_info();
};
__class_type_info::~__class_type_info() {}

class __si_class_type_info : public __class_type_info {
public:
	const __class_type_info *baseType;
	__si_class_type_info(const char *nm, const __class_type_info *base)
		: __class_type_info(nm), baseType(base) {}
	virtual ~__si_class_type_info();
};
__si_class_type_info::~__si_class_type_info() {}

struct __base_class_type_info {
	const __class_type_info *baseType;
	long offsetFlags;
};

class __vmi_class_type_info : public __class_type_info {
public:
	unsigned int flags;
	unsigned int baseCount;
	__base_class_type_info baseInfo[1];
	__vmi_class_type_info(const char *nm, unsigned int fl)
		: __class_type_info(nm), flags(fl), baseCount(0U) {}
	virtual ~__vmi_class_type_info();
};
__vmi_class_type_info::~__vmi_class_type_info() {}

} /* namespace __cxxabiv1 */

extern "C" {

typedef struct WpCxaException {
	void *exceptionType;
	void (*exceptionDestructor)(void *);
	void *unexpectedHandler;
	void *terminateHandler;
	struct WpCxaException *nextException;
	int handlerCount;
	void *adjustedPtr;
} WpCxaException;

static void *sActiveException = NULL;

void *__cxa_allocate_exception(size_t thrownSize)
{
	size_t total = sizeof(WpCxaException) + thrownSize + 16U;
	uint8_t *raw = (uint8_t *)malloc(total);
	if (!raw)
		abort();
	for (size_t i = 0U; i < total; ++i)
		raw[i] = 0U;
	return raw + sizeof(WpCxaException);
}

void __cxa_free_exception(void *thrownException)
{
	if (!thrownException)
		return;
	uint8_t *raw = (uint8_t *)thrownException;
	free(raw - sizeof(WpCxaException));
}

void __cxa_throw(void *thrownException, void *tinfo, void (*dest)(void *))
{
	if (thrownException) {
		uint8_t *raw = (uint8_t *)thrownException;
		WpCxaException *hdr = (WpCxaException *)(raw - sizeof(WpCxaException));
		hdr->exceptionType = tinfo;
		hdr->exceptionDestructor = dest;
		sActiveException = thrownException;
	}
	abort();
}

void *__cxa_begin_catch(void *exceptionObject)
{
	sActiveException = exceptionObject;
	return exceptionObject;
}

void __cxa_end_catch(void)
{
	sActiveException = NULL;
}

void __cxa_rethrow(void)
{
	abort();
}

void __cxa_pure_virtual(void)
{
	abort();
}

void __cxa_call_unexpected(void *exceptionObject)
{
	(void)exceptionObject;
	abort();
}

void *__dynamic_cast(const void *srcPtr, const void *srcType, const void *dstType, ptrdiff_t src2dstOffset)
{
	(void)src2dstOffset;
	if (!srcPtr)
		return NULL;
	if (srcType == dstType)
		return (void *)srcPtr;
	return NULL;
}

} /* extern "C" */
