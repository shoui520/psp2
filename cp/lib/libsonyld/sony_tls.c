/*
 * SCE: thread-local storage. Every thread has one block: the storage of the objects
 * loaded with the program, an area for the objects dlopen() brings, and the vector
 * with the address of each object's part.
 */

#define _GNU_SOURCE	/* mempcpy() */
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>

#include "pthread_private.h"
#include "debug.h"
#include "rtld.h"

#define	R_ARM_TLS_DTPMOD32	17
#define	R_ARM_TLS_DTPOFF32	18
#define	R_ARM_TLS_TPOFF32	19

/* what lies in a thread's block before its thread pointer */
#define	TLS_TCB_OFFSET		256
/* the area for the objects loaded later, and how many of them there may be */
#define	TLS_DYNAMIC_SIZE	1024
#define	TLS_DYNAMIC_MODULES	64
/* the first offset an object's storage may have: the thread pointer's two words */
#define	TLS_TCB_SIZE		8
#define	TLS_BLOCK_SPARE		1184

/* an object with thread-local storage */
struct tls_module {
	struct tls_module	*next;
	int			in_use;
	Obj_Entry		*obj;
	size_t			index;		/* its place in the vector */
	size_t			reserved;
	size_t			size;
};

struct tls_modules {
	struct tls_module	*head;
	struct tls_module	*tail;
	size_t			count;
	size_t			size;		/* where the next object's storage goes */
	size_t			limit;
	size_t			modules_max;
	size_t			offset;		/* of the area in the block */
	size_t			first_index;
};

/* one entry of a thread's vector; the first holds its generation */
union tls_dtv {
	size_t	generation;
	struct {
		void	*address;
		int	reserved;
	} module;
	int	words[2];
};

struct tls_tcb {
	union tls_dtv	*dtv;
};

static struct {
	struct tls_modules	initial;	/* loaded with the program */
	struct tls_modules	dynamic;	/* loaded by dlopen() */
	int			reserved;
	int			tcb_words;
	int			initialized;
	int			(*setup_threads)(void *);
} tls;

int _rtld_tls_tp_offset;

int	__syscall_set_tls(void *);

/* The thread library's function that gives a new object's storage to every thread. */
int
_rtld_tls_set_pthread_parms(int (*setup_threads)(void *))
{
	if (tls.setup_threads == NULL)
		tls.setup_threads = setup_threads;
	return 0;
}

static int
_rtld_tls_place(struct tls_module *module, size_t offset, size_t *end)
{
	Obj_Entry *obj = module->obj;
	size_t align = obj->tlsalign;
	size_t size;

	if (offset == 0)
		offset = TLS_TCB_SIZE;
	offset = (offset + align - 1) / align * align;
	size = obj->tlssize;
	obj->tlsoffset = offset;
	*end = offset + size;
	module->size = size;
	return 0;
}

/* dlclose(): the object's place may be given to another. */
int
_rtld_tls_free(const Obj_Entry *obj)
{
	struct tls_module *module;

	for (module = tls.dynamic.head; module != NULL; module = module->next) {
		if (module->obj == obj) {
			printf("dlclose. obj=%p\n", obj);
			module->in_use = 0;
			return 0;
		}
	}
	return 0;
}

/*
 * One object's storage in a thread's block, as the object's file has it. The thread
 * library calls this and the next function by their _pth names.
 */
__strong_alias(_rtld_tls_setup_image_of_obj_pth,_rtld_tls_setup_image_of_obj)
__strong_alias(_rtld_tls_setup_image_pth,_rtld_tls_setup_image)

int
_rtld_tls_setup_image_of_obj(void *arg, void *tp)
{
	struct tls_module *module = arg;
	struct tls_tcb *tcb = tp;
	Obj_Entry *obj = module->obj;
	char *storage;

	storage = (char *)tcb + obj->tlsoffset;
	tcb->dtv[module->index].module.address = storage;
	storage = mempcpy(storage, (void *)(obj->tlsinit + (Elf_Addr)obj->relocbase),
	    obj->tlsinitsize);
	memset(storage, 0, obj->tlssize - obj->tlsinitsize);
	return 0;
}

/* A new thread's block made ready; its thread pointer is given back. */
int
_rtld_tls_setup_image(void *block, void **tp)
{
	struct tls_tcb *tcb = (struct tls_tcb *)((Elf_Addr)block + TLS_TCB_OFFSET);
	struct tls_module *module;
	union tls_dtv *dtv;

	tls.tcb_words = (void **)tcb - (void **)block;
	dtv = (union tls_dtv *)((Elf_Addr)tcb + (tls.initial.size + tls.dynamic.limit));
	tcb->dtv = dtv;
	dtv->generation = 1;
	for (module = tls.initial.head; module != NULL; module = module->next)
		_rtld_tls_setup_image_of_obj(module, tcb);
	for (module = tls.dynamic.head; module != NULL; module = module->next)
		_rtld_tls_setup_image_of_obj(module, tcb);
	*tp = tcb;
	return 0;
}

/* The first thread's block, once the program's objects are loaded. */
int
_rtld_tls_init(void)
{
	struct {
		void	*tp;
		void	*block;
	} first;
	size_t size, storage_size, dtv_size;
	void *block;

	storage_size = tls.initial.size + TLS_DYNAMIC_SIZE;
	dtv_size = tls.initial.count * sizeof(union tls_dtv) + TLS_BLOCK_SPARE;
	size = (storage_size + _rtld_pagesz + (dtv_size + 15)) & -_rtld_pagesz;
	block = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	memset(block, 0, size);
	tls.dynamic.modules_max = TLS_DYNAMIC_MODULES;
	tls.dynamic.limit = TLS_DYNAMIC_SIZE;
	tls.dynamic.offset = tls.initial.size;
	tls.dynamic.first_index = tls.initial.count + 1;
	tls.dynamic.count = 0;
	tls.dynamic.size = 0;
	first.block = block;
	_rtld_tls_setup_image(block, &first.tp);
	__syscall_set_tls(first.tp);
	_rtld_tls_tp_offset = (char *)first.tp - (char *)block;
	tls.initialized = 1;
	return 0;
}

static struct tls_module *
_rtld_tls_module_add(struct tls_modules *modules, Obj_Entry *obj)
{
	struct tls_module *module;

	module = xmalloc(sizeof(*module));
	module->next = NULL;
	module->index = obj->tlsindex;
	module->in_use = 1;
	module->obj = obj;
	if (modules->tail != NULL)
		modules->tail->next = module;
	else
		modules->head = module;
	modules->tail = module;
	return module;
}

/* An object's PT_TLS segment. */
int
_rtld_tls_digest_phdr(Obj_Entry *obj, const Elf_Phdr *phdr)
{
	struct tls_module *module;
	size_t end;

	obj->tlsinitsize = phdr->p_filesz;
	obj->tlssize = phdr->p_memsz;
	obj->tlsalign = phdr->p_align;
	obj->tlsinit = phdr->p_vaddr;
	obj->tlsphdr = phdr;

	if (!tls.initialized) {
		obj->tlsindex = tls.initial.count + 1;
		module = _rtld_tls_module_add(&tls.initial, obj);
		tls.initial.count++;
		_rtld_tls_place(module, tls.initial.size, &end);
		tls.initial.size = end;
		return 0;
	}

	/* the place of an object closed since, if this one fits */
	for (module = tls.dynamic.head; module != NULL; module = module->next) {
		if (!module->in_use && obj->tlssize <= module->size)
			break;
	}
	if (module != NULL) {
		Obj_Entry *old = module->obj;

		module->index = obj->tlsindex;
		module->in_use = 1;
		module->obj = obj;
		_rtld_tls_place(module, old->tlsoffset, &end);
	} else {
		obj->tlsindex = tls.dynamic.first_index + tls.dynamic.count;
		module = _rtld_tls_module_add(&tls.dynamic, obj);
		tls.dynamic.count++;
		_rtld_tls_place(module, tls.dynamic.size, &end);
		tls.dynamic.size = end;
	}
	if (tls.setup_threads != NULL)
		(*tls.setup_threads)(module);
	else
		_rtld_tls_setup_image_of_obj(module, __aeabi_read_tp());
	return 0;
}

/* The relocations of thread-local storage; nonzero for any other. */
int
_rtld_tls_relocate(const Obj_Entry *obj, const Elf_Rela *rela)
{
	Elf_Addr *where = (Elf_Addr *)(obj->relocbase + rela->r_offset);
	const Obj_Entry *defobj;
	const Elf_Sym *def;

	switch (ELF_R_TYPE(rela->r_info)) {
	case R_ARM_TLS_DTPOFF32:
		def = _rtld_find_symdef(ELF_R_SYM(rela->r_info), obj, &defobj, false);
		if (def == NULL)
			return -1;
		*where = def->st_value + rela->r_addend;
		return 0;
	case R_ARM_TLS_TPOFF32:
		def = _rtld_find_symdef(ELF_R_SYM(rela->r_info), obj, &defobj, false);
		if (def == NULL)
			return -1;
		*where = def->st_value + defobj->tlsoffset + rela->r_addend;
		return 0;
	case R_ARM_TLS_DTPMOD32:
		if (ELF_R_SYM(rela->r_info) == 0)
			defobj = obj;
		else if (_rtld_find_symdef(ELF_R_SYM(rela->r_info), obj, &defobj,
		    false) == NULL)
			return -1;
		*where = defobj->tlsindex;
		return 0;
	default:
		return -1;
	}
}
