# os0:sm/update_service_sm.self (SceSblUpdateServiceSm), a secure module. See ../Makefile.
MODULE := update_service_sm
EXTRA_CFLAGS := -DSM_NO_SHA256_STREAM
SOURCES := \
	update_service_sm.c \
	../aimgr.c \
	../sm_heap.c \
	../sm_runtime.c \
	../cf_loader.c \
	../rsa_srvk.c \
	../sm_syscall.c \
	../string.c \
	../muldiv.c

include ../sm.mk
