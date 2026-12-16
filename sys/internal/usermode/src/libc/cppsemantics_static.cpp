// cppsemantics_static.cpp: C++03 static-libc variant of cppsemantics.cpp (ARM EHABI C++
// exception semantics without C++11 dependent exceptions/referenceCount or _Debug_message,
// allocating the per-thread emergency buffer via malloc(128)).
#include <exception>
#include <typeinfo>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "unwinder.h"
#include "../../../../../toolchains/libsnc/rtti.h"

#define EMERGENCY_BUFFER_SIZE	128

static const char ARMCPP_EXCEPTION_CLASS[8] = {
	'A', 'R', 'M', '\0', 'C', '+', '+', '\0'
};

/* C++03 __cxa_exception header (120 bytes; ucb at offset 0x20, no referenceCount/reserved) */
struct __cxa_exception {
	const _STD type_info *exceptionType;
	void (*exceptionDestructor)(void *);
	_STD unexpected_handler unexpectedHandler;
	_STD terminate_handler terminateHandler;
	__cxa_exception *nextCaughtException;
	int handlerCount;
	__cxa_exception *nextPropagatingException;
	int propagationCount;
	_Unwind_Control_Block ucb;
};

struct __cxa_eh_globals {
	unsigned int uncaughtExceptions;
	_STD unexpected_handler unexpectedHandler;
	_STD terminate_handler terminateHandler;
	bool implementation_ever_called_terminate;
	void (*call_hook)();
	__cxa_exception *caughtExceptions;
	__cxa_exception *propagatingExceptions;
	void *emergency_buffer;
	int initialized;
};

typedef enum {
	ctm_failed = 0,
	ctm_succeeded = 1,
	ctm_succeeded_with_ptr_to_base = 2
} __cxa_type_match_result;

extern "C" {
__cxa_eh_globals *__rt_eh_globals_addr(void);
void __cxa_bad_typeid(void);
int __derived_to_base_conversion(void **objptr, void **foundptr,
	const _STD type_info *srctype, const _STD type_info *dsttype,
	char **indirect_ptr, int check_access);
}

using __cxxabiv1::__pbase_type_info;
using __cxxabiv1::__pointer_type_info;
using __cxxabiv1::__si_class_type_info;
using __cxxabiv1::__vmi_class_type_info;

static inline __cxa_exception *ucbp_to_ep(_Unwind_Control_Block *ucbp)
	{
	return ((__cxa_exception *)((char *)ucbp - offsetof(__cxa_exception, ucb)));
	}

static inline __cxa_exception *object_to_ep(void *object)
	{
	return ((__cxa_exception *)object - 1);
	}

static inline bool is_armcpp_exception(const _Unwind_Control_Block *ucbp)
	{
	const unsigned int *w = (const unsigned int *)ucbp->exception_class;
	const unsigned int *e = (const unsigned int *)ARMCPP_EXCEPTION_CLASS;

	return (w[0] == e[0] && w[1] == e[1]);
	}

static inline void *emergency_buffer_init(void)
	{
	unsigned char *buffer = (unsigned char *)malloc(EMERGENCY_BUFFER_SIZE);

	if (buffer == 0)
		return (0);
	buffer[0] = 0;
	return (buffer);
	}

static void default_unexpected_handler();
static void default_terminate_handler();
static void exception_cleanup(_Unwind_Reason_Code, _Unwind_Control_Block *);

static inline void eh_globals_init(__cxa_eh_globals *g)
	{
	g->uncaughtExceptions = 0;
	g->implementation_ever_called_terminate = false;
	g->unexpectedHandler = default_unexpected_handler;
	g->call_hook = 0;
	g->terminateHandler = default_terminate_handler;
	g->caughtExceptions = 0;
	g->propagatingExceptions = 0;
	g->emergency_buffer = emergency_buffer_init();
	}

extern "C" __cxa_eh_globals *__cxa_get_globals()
	{
	__cxa_eh_globals *g = __rt_eh_globals_addr();

	if (!g->initialized)
		{
		g->initialized = 1;
		eh_globals_init(g);
		}
	else if (g->terminateHandler == 0)
		eh_globals_init(g);
	return (g);
	}

static inline void *emergency_buffer_alloc(void *buffer, size_t size)
	{
	unsigned char *buf = (unsigned char *)buffer;

	if (size <= EMERGENCY_BUFFER_SIZE - 4 && buf != 0 && buf[0] == 0)
		{
		buf[0] = 1;
		return (buf + 4);
		}
	return (0);
	}

static inline void emergency_buffer_free(void *buffer, void *addr)
	{
	unsigned char *buf = (unsigned char *)buffer;

	if (buf != 0 && (unsigned char *)addr == buf + 4)
		buf[0] = 0;
	else
		free(addr);
	}

static inline void eh_call_terminate(_Unwind_Control_Block *ucbp)
	{
	__cxa_eh_globals *g = __cxa_get_globals();

	if (ucbp != 0 && is_armcpp_exception(ucbp))
		g->call_hook = ucbp_to_ep(ucbp)->terminateHandler;
	else
		g->call_hook = g->terminateHandler;
	g->implementation_ever_called_terminate = true;
	_STD terminate();
	}

extern "C" void *__cxa_allocate_exception(size_t size)
	{
	size_t total = size + sizeof(__cxa_exception);
	__cxa_eh_globals *g = __cxa_get_globals();
	__cxa_exception *ep = (__cxa_exception *)malloc(total);

	if (ep == 0)
		{
		ep = (__cxa_exception *)emergency_buffer_alloc(g->emergency_buffer, total);
		if (ep == 0)
			eh_call_terminate(0);
		}
	for (int i = 0; i < 8; ++i)
		ep->ucb.exception_class[i] = ARMCPP_EXCEPTION_CLASS[i];
	ep->ucb.exception_cleanup = 0;
	ep->nextCaughtException = 0;
	ep->nextPropagatingException = 0;
	ep->ucb.unwinder_cache.reserved1 = 0;
	ep->terminateHandler = g->terminateHandler;
	ep->handlerCount = 0;
	ep->propagationCount = 0;
	ep->unexpectedHandler = g->unexpectedHandler;
	return (ep + 1);
	}

__attribute__((noinline))
static __cxa_exception *get_foreign_intermediary(__cxa_exception *head_ep,
	_Unwind_Control_Block *ucbp)
	{
	const unsigned int *w = (const unsigned int *)ucbp->exception_class;

	if (head_ep != 0)
		{
		const unsigned int *hw = (const unsigned int *)head_ep->ucb.exception_class;

		if (hw[0] == w[0] && hw[1] == w[1]
			&& head_ep->exceptionType == (const _STD type_info *)ucbp)
			return (head_ep);
		}
	__cxa_exception *ep = object_to_ep(__cxa_allocate_exception(0));

	for (int i = 0; i < 8; ++i)
		ep->ucb.exception_class[i] = ucbp->exception_class[i];
	ep->propagationCount = 0;
	ep->handlerCount = 0;
	ep->nextCaughtException = 0;
	ep->exceptionType = (const _STD type_info *)ucbp;
	return (ep);
	}

extern "C" void *__cxa_begin_catch(_Unwind_Control_Block *ucbp)
	{
	void *object = (void *)ucbp->barrier_cache.bitpattern[0];
	__cxa_eh_globals *g = __cxa_get_globals();
	__cxa_exception *ep;

	if (is_armcpp_exception(ucbp))
		{
		ep = ucbp_to_ep(ucbp);
		--ep->propagationCount;
		--g->uncaughtExceptions;
		}
	else
		ep = get_foreign_intermediary(g->caughtExceptions, ucbp);
	++ep->handlerCount;
	if (ep->nextCaughtException == 0)
		{
		ep->nextCaughtException = g->caughtExceptions;
		g->caughtExceptions = ep;
		}
	_Unwind_Complete(ucbp);
	return (object);
	}

extern "C" __attribute__((noinline)) void __cxa_call_terminate(_Unwind_Control_Block *ucbp)
	{
	if (ucbp != 0)
		__cxa_begin_catch(ucbp);
	eh_call_terminate(ucbp);
	}

extern "C" __cxa_type_match_result __cxa_type_match(_Unwind_Control_Block *ucbp,
	const _STD type_info *rttip, bool is_reference_type, void **matched_object)
	{
	if (!is_armcpp_exception(ucbp))
		return (ctm_failed);

	const _STD type_info *thrown = ucbp_to_ep(ucbp)->exceptionType;
	void *object = ucbp_to_ep(ucbp) + 1;
	void *result_obj = object;
	int ptr_depth = 0;
	bool const_path = true;

	for (;;)
		{
		if (*thrown == *rttip)
			{
			*matched_object = result_obj;
			return (ctm_succeeded);
			}
		const _STD type_info *thrown_ti = thrown ? &typeid(*thrown) : (__cxa_bad_typeid(), (const _STD type_info *)0);
		const _STD type_info *catch_ti = rttip ? &typeid(*rttip) : (__cxa_bad_typeid(), (const _STD type_info *)0);

		if ((*thrown_ti == typeid(__pointer_type_info)
			|| *catch_ti == typeid(__pointer_type_info))
			&& *thrown_ti != *catch_ti)
			return (ctm_failed);
		if (*thrown_ti != typeid(__pointer_type_info))
			break;

		const __pbase_type_info *tp = (const __pbase_type_info *)thrown;
		const __pbase_type_info *cp = (const __pbase_type_info *)rttip;
		unsigned int tq = tp->__flags & 3;
		unsigned int cq = cp->__flags & 3;

		++ptr_depth;
		if ((tq & ~cq) != 0 || ((cq & ~tq) != 0 && !const_path))
			return (ctm_failed);
		if ((cq & 1) == 0)
			const_path = false;
		thrown = tp->__pointee;
		rttip = cp->__pointee;
		if (object != 0)
			object = *(void **)object;
		}
	if (ptr_depth == 1 && *rttip == typeid(void))
		{
		if (is_reference_type)
			return (ctm_failed);
		*matched_object = result_obj;
		return (ctm_succeeded);
		}
	if (ptr_depth == 0 || (ptr_depth == 1 && !is_reference_type))
		{
		const _STD type_info *thrown_ti = thrown ? &typeid(*thrown) : (__cxa_bad_typeid(), (const _STD type_info *)0);
		void *converted;

		if ((*thrown_ti == typeid(__si_class_type_info)
			|| *thrown_ti == typeid(__vmi_class_type_info))
			&& __derived_to_base_conversion(&object, &converted, thrown, rttip, 0, 0))
			{
			*matched_object = converted;
			return (ptr_depth == 0 ? ctm_succeeded : ctm_succeeded_with_ptr_to_base);
			}
		}
	return (ctm_failed);
	}

extern "C" void __cxa_end_catch()
	{
	__cxa_eh_globals *g = __cxa_get_globals();
	__cxa_exception *ep = g->caughtExceptions;

	if (ep == 0)
		_STD terminate();
	if (--ep->handlerCount == 0)
		{
		bool foreign = !is_armcpp_exception(&ep->ucb);
		_Unwind_Control_Block *ucbp = &ep->ucb;

		g->caughtExceptions = ep->nextCaughtException;
		unsigned int prop = ep->propagationCount;

		if (foreign)
			{
			ucbp = (_Unwind_Control_Block *)ep->exceptionType;
			emergency_buffer_free(__cxa_get_globals()->emergency_buffer, ep);
			}
		else
			ep->nextCaughtException = 0;
		if (prop == 0)
			_Unwind_DeleteException(ucbp);
		}
	}

extern "C" void __cxa_call_unexpected(_Unwind_Control_Block *ucbp)
	{
	__cxa_eh_globals *g = __cxa_get_globals();

	__cxa_begin_catch(ucbp);
	if (is_armcpp_exception(ucbp))
		g->call_hook = ucbp_to_ep(ucbp)->unexpectedHandler;
	else
		g->call_hook = g->unexpectedHandler;
	try
		{
		_STD unexpected();
		}
	catch (...)
		{
		__cxa_exception *thrown_ep = g->caughtExceptions;
		unsigned int count = ucbp->barrier_cache.bitpattern[1];
		unsigned int stride = ucbp->barrier_cache.bitpattern[2];
		const unsigned int *rtti_list = (const unsigned int *)ucbp->barrier_cache.bitpattern[3];

		if (stride == 0)
			stride = 4;
		for (unsigned int i = 0; i < count; ++i)
			{
			unsigned int offset = rtti_list[i];
			const _STD type_info *spec = (const _STD type_info *)((unsigned int)&rtti_list[i]
				+ ((int)(offset << 1) >> 1));
			void *matched;

			if (__cxa_type_match(&thrown_ep->ucb, spec, false, &matched) != ctm_failed)
				throw;
			}
		for (unsigned int i = 0; i < count; ++i)
			{
			unsigned int offset = rtti_list[i];
			const _STD type_info *spec = (const _STD type_info *)((unsigned int)&rtti_list[i]
				+ ((int)(offset << 1) >> 1));

			if (*spec == typeid(_STD bad_exception))
				throw _STD bad_exception();
			}
		eh_call_terminate(ucbp);
		}
	}

extern "C" void __cxa_throw(void *object, const _STD type_info *type,
	void (*dtor)(void *))
	{
	__cxa_exception *ep = object_to_ep(object);

	ep->exceptionDestructor = dtor;
	ep->exceptionType = type;
	ep->ucb.exception_cleanup = exception_cleanup;
	ep->propagationCount = 1;
	++__cxa_get_globals()->uncaughtExceptions;
	_Unwind_Activity(&ep->ucb, _UAACT_STARTING, (unsigned int)type);
	_Unwind_RaiseException(&ep->ucb);
	__cxa_call_terminate(&ep->ucb);
	}

extern "C" void __cxa_rethrow()
	{
	__cxa_eh_globals *g = __cxa_get_globals();
	__cxa_exception *ep = g->caughtExceptions;

	if (ep == 0)
		eh_call_terminate(0);
	++ep->propagationCount;
	_Unwind_Control_Block *ucbp = &ep->ucb;
	bool foreign = !is_armcpp_exception(ucbp);

	if (!foreign)
		++g->uncaughtExceptions;
	else
		ucbp = (_Unwind_Control_Block *)ep->exceptionType;
	_Unwind_Activity(ucbp, _UAACT_STARTING, foreign ? 0 : (unsigned int)ep->exceptionType);
	_Unwind_RaiseException(ucbp);
	__cxa_call_terminate(ucbp);
	}

extern "C" bool __cxa_begin_cleanup(_Unwind_Control_Block *ucbp)
	{
	__cxa_eh_globals *g = __cxa_get_globals();
	__cxa_exception *ep;

	if (is_armcpp_exception(ucbp))
		ep = ucbp_to_ep(ucbp);
	else
		{
		ep = get_foreign_intermediary(g->propagatingExceptions, ucbp);
		++ep->propagationCount;
		}
	if (ep->propagationCount == 1)
		{
		ep->nextPropagatingException = g->propagatingExceptions;
		g->propagatingExceptions = ep;
		}
	return (true);
	}

extern "C" _Unwind_Control_Block *__ARM_cxa_end_cleanup()
	{
	__cxa_eh_globals *g = __cxa_get_globals();
	__cxa_exception *ep = g->propagatingExceptions;

	if (ep == 0)
		_STD terminate();
	_Unwind_Control_Block *ucbp = &ep->ucb;

	if (is_armcpp_exception(ucbp))
		{
		if (ep->propagationCount == 1)
			g->propagatingExceptions = ep->nextPropagatingException;
		}
	else
		{
		ucbp = (_Unwind_Control_Block *)ep->exceptionType;
		if (ep->propagationCount == 1)
			{
			g->propagatingExceptions = ep->nextPropagatingException;
			emergency_buffer_free(__cxa_get_globals()->emergency_buffer, ep);
			}
		else
			--ep->propagationCount;
		}
	return (ucbp);
	}

static void default_unexpected_handler()
	{
	_STD terminate();
	}

static void default_terminate_handler()
	{
	abort();
	}

static void exception_cleanup(_Unwind_Reason_Code, _Unwind_Control_Block *ucbp)
	{
	__cxa_eh_globals *g = __cxa_get_globals();
	__cxa_exception *ep = ucbp_to_ep(ucbp);

	if (ep->handlerCount != 0)
		{
		--ep->propagationCount;
		--g->uncaughtExceptions;
		}
	else
		{
		try
			{
			if (ep->exceptionDestructor != 0)
				ep->exceptionDestructor(ep + 1);
			}
		catch (...)
			{
			emergency_buffer_free(__cxa_get_globals()->emergency_buffer, ep);
			throw;
			}
		emergency_buffer_free(__cxa_get_globals()->emergency_buffer, ep);
		}
	}
