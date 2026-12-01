/*
 * SCE: what Sony's dynamic linker has of its own: the list of the loaded objects for
 * ldd, prelink's checks, the thread library's cancel type, the unwinder's tables and
 * the linker's lock.
 */

#include <sys/types.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <libgen.h>

#include "pthread_private.h"
#include "debug.h"
#include "rtld.h"

#define	PT_ARM_EXIDX	0x70000001

/* the linker's lock: one thread may take it again and again */
struct rtld_lock {
	void	*owner;		/* the thread pointer of the thread that holds it */
	int	count;		/* how often it took it again */
	int	word;
};

const char *_rtld_warn;
const char *_rtld_debug_env;
bool _rtld_warn_unresolved;
int (*_rtld_setcanceltype)(int, int *);
struct __pthread_st *_rtld_main_thread;

static const char *trace_loaded_objects;
static struct rtld_lock rtld_lock;

static void
_rtld_trace_clear(Obj_Entry *obj)
{
	Needed_Entry *needed;

	for (needed = obj->needed; needed != NULL; needed = needed->next) {
		if (needed->obj != NULL) {
			_rtld_trace_clear(needed->obj);
			needed->obj->printed = 0;
		}
	}
}

static void
_rtld_trace_print(Obj_Entry *obj)
{
	Needed_Entry *needed;

	for (needed = obj->needed; needed != NULL; needed = needed->next) {
		const char *name = obj->strtab + needed->name;

		if (needed->obj == NULL) {
			if (strcmp(name, "libsonyld.so") != 0)
				xprintf("\t %s  not found\n", name);
		} else if (!needed->obj->printed) {
			xprintf("\t %s => %s\n", name, needed->obj->path);
			needed->obj->printed = 1;
			_rtld_trace_print(needed->obj);
		}
	}
}

static void
_rtld_trace_unused(Obj_Entry *obj)
{
	static bool first = true;
	Needed_Entry *needed;

	for (needed = obj->needed; needed != NULL; needed = needed->next) {
		if (needed->obj == NULL)
			continue;
		_rtld_trace_unused(needed->obj);
		if (!needed->obj->printed) {
			if (first) {
				xprintf("Unused direct dependent libraries\n");
				first = false;
			}
			xprintf("\t%s\n", needed->obj->path);
			needed->obj->printed = 1;
		}
	}
}

static void
_rtld_trace_exit(void)
{
	Obj_Entry *obj;
	Search_Path *path;
	Needed_Entry *needed;

	while ((obj = _rtld_objlist) != NULL) {
		_rtld_objlist = obj->next;
		while ((path = obj->rpaths) != NULL) {
			obj->rpaths = path->sp_next;
			free(__UNCONST(path->sp_path));
			free(path);
		}
		while ((needed = obj->needed) != NULL) {
			obj->needed = needed->next;
			free(needed);
		}
		munmap(obj->mapbase, obj->mapsize);
		free(obj->path);
		free(obj);
	}
	_rtld_objtail = &_rtld_objlist;
	_rtld_objmain = NULL;
	exit(0);
}

/* ldd: the objects the program needs, and nothing run. */
void
_rtld_trace_loaded_objects(void)
{
	trace_loaded_objects = getenv("LD_TRACE_LOADED_OBJECTS");
	_rtld_warn = getenv("LD_WARN");
	if (_rtld_warn != NULL && *_rtld_warn != '\0')
		_rtld_warn_unresolved = true;

	if (trace_loaded_objects != NULL && !_rtld_warn_unresolved) {
		_rtld_debug_env = getenv("LD_DEBUG");
		if (_rtld_debug_env != NULL &&
		    strcmp(_rtld_debug_env, "\"unused\"") == 0) {
			_rtld_trace_clear(_rtld_objmain);
			if (_rtld_relocate_objects(_rtld_objmain, false) == -1)
				_rtld_die();
			_rtld_trace_unused(_rtld_objmain);
			_rtld_trace_exit();
		} else {
			_rtld_trace_print(_rtld_objmain);
			xprintf("\t\t%s\n", _rtld_objself.path);
			_rtld_trace_exit();
		}
	}
	if (trace_loaded_objects != NULL) {
		_rtld_trace_print(_rtld_objmain);
		xprintf("\t\t%s\n", _rtld_objself.path);
		_rtld_trace_exit();
	}
}

/* What prelink found bound otherwise than the object's own relocations say. */
void
_rtld_prelink_conflicts(const Obj_Entry *obj)
{
	const Elf_Rela *rela, *relalim;

	rela = obj->conflict;
	relalim = (const Elf_Rela *)((const char *)rela + obj->conflictsz);
	for (; rela < relalim; rela++)
		*(Elf_Addr *)rela->r_offset = rela->r_addend;
}

void
_rtld_set_dlfuncs(Obj_Entry *obj)
{
	for (; obj != NULL; obj = obj->next) {
		obj->magic = RTLD_MAGIC;
		obj->version = RTLD_VERSION;
		obj->dlopen = __dlopen;
		obj->dlsym = __dlsym;
		obj->dlerror = dlerror;
		obj->dlclose = __dlclose;
	}
}

static int
_rtld_basename_cmp(const char *path, const char *other)
{
	char *pathcopy, *othercopy;
	int result;

	pathcopy = xstrdup(path);
	othercopy = xstrdup(other);
	result = strcmp(basename(pathcopy), basename(othercopy));
	xfree(pathcopy);
	xfree(othercopy);
	return result;
}

static __inline bool
_rtld_prelink_match(const Obj_Entry *obj, const Elf_Lib *lib, const Obj_Entry *loaded)
{
	return lib->l_time_stamp == loaded->prelinked &&
	    lib->l_checksum == loaded->checksum &&
	    _rtld_basename_cmp(obj->strtab + lib->l_name, loaded->path) == 0 &&
	    loaded->relocbase == 0;
}

/*
 * Whether the objects loaded behind a prelinked program are the ones it was prelinked
 * with, each where prelink put it; the linker itself may stand anywhere in the list.
 */
int
_rtld_prelink_verify(const Obj_Entry *obj, const Obj_Entry *self)
{
	const Elf_Lib *lib, *liblim;
	const Obj_Entry *loaded;

	lib = obj->liblist;
	liblim = (const Elf_Lib *)((const char *)lib + obj->liblistsz);
	loaded = obj->next;
	for (; lib < liblim; lib++) {
		if (loaded == NULL && lib + 1 != liblim)
			break;
		if (loaded != NULL && _rtld_prelink_match(obj, lib, loaded))
			loaded = loaded->next;
		else if (!_rtld_prelink_match(obj, lib, self))
			return -1;
	}
	if (lib == liblim && loaded == NULL)
		return 0;
	return -1;
}

void
_rtld_set_cancel_val(int (*setcanceltype)(int, int *), struct __pthread_st *thread)
{
	_rtld_setcanceltype = setcanceltype;
	_rtld_main_thread = thread;
}

/* The unwinding table of the object an address lies in, for the exception handling. */
int
_sony_rtld_exidx(const void *pc, Elf_Addr *base, int *size)
{
	const Obj_Entry *obj;
	const Elf_Ehdr *ehdr;
	const Elf_Phdr *phdr, *phlimit;
	int canceltype;
	int found;

	_rtld_cancel_defer(canceltype);
	_rtld_lock();
	obj = _rtld_obj_from_addr(pc);
	if (obj == NULL) {
		_rtld_error("No object contains address");
		_rtld_unlock();
		_rtld_cancel_restore(canceltype);
		return 0;
	}
	found = 0;
	ehdr = (const Elf_Ehdr *)obj->mapbase;
	phdr = (const Elf_Phdr *)(obj->mapbase + ehdr->e_phoff);
	phlimit = phdr + ehdr->e_phnum;
	for (; phdr < phlimit; phdr++) {
		if (phdr->p_type == PT_ARM_EXIDX) {
			*base = (Elf_Addr)obj->relocbase + phdr->p_vaddr;
			*size = phdr->p_memsz;
			found = 1;
			break;
		}
	}
	_rtld_unlock();
	_rtld_cancel_restore(canceltype);
	return found;
}

int *
__rtld_getmutexaddr(void)
{
	return &rtld_lock.word;
}

void
_rtld_unlock(void)
{
	if (__aeabi_read_tp() != rtld_lock.owner)
		return;
	if (rtld_lock.count > 0) {
		rtld_lock.count--;
		return;
	}
	rtld_lock.owner = NULL;
	pthread_lowlevel_unlock(&rtld_lock.word);
}

void
_rtld_lock(void)
{
	void *self = __aeabi_read_tp();

	if (self == rtld_lock.owner) {
		rtld_lock.count++;
		return;
	}
	pthread_lowlevel_lock(&rtld_lock.word);
	rtld_lock.owner = self;
	rtld_lock.count = 0;
}
