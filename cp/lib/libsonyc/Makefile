# libsonyc: Sony CE Linux's C library of the CP's root file system (/lib/libsonyc.so), NetBSD
# 4.0's libc on Linux's system calls. So far its headers only, for the programs built against
# it: NetBSD 4.0's (contrib/cp/netbsd-4.0, the files those programs read) with what the
# library changes for Linux (netbsd-4.0-libsonyc.patch: 32-bit file offsets, its struct stat,
# Linux's open flags and ioctl commands), installed as NetBSD's own build installs them.
#
#   headers   $(O)/include
#
# Not converted yet: errno.h has NetBSD's numbers (the library returns Linux's; the two agree
# up to 34), and the library itself is not built.

R := $(abspath $(CURDIR)/../../..)
O ?= $(R)/build-cp/libsonyc
NETBSD := $(R)/contrib/cp/netbsd-4.0
SRC := $(O)/src
INC := $(O)/include

# <folder of the NetBSD tree>:<folder under include>
INCDIRS := include: sys/sys:sys sys/arch/arm/include:arm sys/arch/arm/include/arm32:arm/arm32 \
	sys/arch/evbarm/include:machine common/include/prop:prop
# sys/sys/Makefile's INCSYMLINKS, for the headers there are
INCSYMLINKS := fcntl.h

headers: $(INC)/.installed

# the pristine files copied over whatever an earlier run patched, then Sony's changes
$(SRC)/.patched: netbsd-4.0-libsonyc.patch
	mkdir -p $(SRC)
	cp -a $(NETBSD)/include $(NETBSD)/sys $(NETBSD)/common $(NETBSD)/lib $(SRC)/
	cd $(SRC) && patch -s --strip=1 < $(CURDIR)/netbsd-4.0-libsonyc.patch
	touch $@

$(INC)/.installed: $(SRC)/.patched
	mkdir -p $(INC)
	for d in $(INCDIRS); do \
		mkdir -p $(INC)/$${d#*:} && cp $(SRC)/$${d%%:*}/*.h $(INC)/$${d#*:}/ || exit 1; \
	done
	cp $(SRC)/lib/libpthread/pthread_types.h $(INC)/
	for h in $(INCSYMLINKS); do ln -sf sys/$$h $(INC)/$$h || exit 1; done
	touch $@

.PHONY: headers
