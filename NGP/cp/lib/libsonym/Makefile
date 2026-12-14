# libsonym: the math library of the CP's root file system (/lib/libsonym.so), NetBSD 3.1's
# libm (contrib/cp/netbsd-3.1/lib/libm), the C sources alone, 69 of them: the double and
# float functions Sony kept, with the kernels and helpers they call. One change
# (netbsd-3.1-libsonym.patch): the error handling mode is a constant, POSIX's, where
# NetBSD's library reads it from _fdlib_version, so the wrappers test nothing,
# __kernel_standard() only sets errno and the value to return, and s_lib_version.c is not
# built. The library exports 36 names (libsonym.exports): what the wrappers and s_*.c
# files define that Sony's export list has; the __ieee754_* and __kernel_* functions and
# the unlisted s_*.c ones (atanf, copysignf, expm1, floorf, matherr, roundf, scalbnf) stay
# inside.
# Compiled and linked as libsonyc is (../libsonyc/Makefile), the objects in the library's
# order (the sources' names in order); the float helpers come from the compiler's
# libgcc.a.
#
#   make -C cp/lib/libsonym CROSS_COMPILE=<prefix> [O=<output>] [LIBC=<libsonyc's output>]
#
# LIBC is ../libsonyc's output folder, built first (headers, startfiles, library).

R := $(abspath $(CURDIR)/../../../..)
O ?= $(R)/build-cp/libsonym
LIBC ?= $(R)/build-cp/libsonyc
NETBSD := $(R)/contrib/cp/netbsd-3.1
SRC := $(O)/src
OBJ := $(O)/obj
LIB := $(O)/lib

CC := $(CROSS_COMPILE)gcc
LD := $(CROSS_COMPILE)ld
STRIP := $(CROSS_COMPILE)strip

# the C library's flags, and the definitions of NetBSD's lib/libm/Makefile (without
# LIBM_SCCS: the library names no source's revision)
CFLAGS := -O2 -fPIC -fno-omit-frame-pointer -ffunction-sections -nostdinc \
	-isystem $(LIBC)/include \
	-isystem $(shell $(CC) -print-file-name=include) \
	-D_LIBC -D_REENTRANT -D_MULTI_LIBM -D_POSIX_MODE \
	-I$(LIBC)/src/lib/libc/include

# the library's object order
SOURCES := e_acos.c e_acosf.c e_asin.c e_atan2.c e_atan2f.c e_cosh.c e_exp.c e_expf.c \
	e_fmod.c e_log.c e_log10.c e_logf.c e_pow.c e_rem_pio2.c e_rem_pio2f.c e_sinh.c e_sqrt.c \
	e_sqrtf.c k_cos.c k_cosf.c k_rem_pio2.c k_rem_pio2f.c k_sin.c k_sinf.c k_standard.c \
	k_tan.c s_atan.c s_atanf.c s_ceil.c s_ceilf.c s_copysign.c s_copysignf.c s_cos.c s_cosf.c \
	s_expm1.c s_finite.c s_finitef.c s_floor.c s_floorf.c s_frexp.c s_isnanf.c s_matherr.c \
	s_modf.c s_modff.c s_rint.c s_round.c s_roundf.c s_scalbn.c s_scalbnf.c s_sin.c s_sinf.c \
	s_tan.c s_tanh.c w_acos.c w_acosf.c w_asin.c w_atan2.c w_atan2f.c w_cosh.c w_exp.c \
	w_expf.c w_fmod.c w_log.c w_log10.c w_logf.c w_pow.c w_sinh.c w_sqrt.c w_sqrtf.c
OBJECTS := $(addprefix $(OBJ)/,$(SOURCES:.c=.o))

all: $(LIB)/libsonym.so

# the pristine files copied over whatever an earlier run patched, then Sony's change
$(SRC)/.patched: netbsd-3.1-libsonym.patch
	mkdir -p $(SRC)/lib
	cp -a $(NETBSD)/lib/libm $(SRC)/lib/
	cd $(SRC) && patch -s --strip=1 < $(CURDIR)/netbsd-3.1-libsonym.patch
	touch $@

$(OBJ)/%.o: $(SRC)/.patched
	mkdir -p $(OBJ)
	cd $(SRC)/lib/libm/src && $(CC) $(CFLAGS) -I. -c $*.c -o $@

$(O)/libsonym_pic.o: $(OBJECTS)
	$(LD) -r -o $@ $(OBJECTS)

$(O)/libsonym.map: libsonym.exports
	mkdir -p $(O)
	(echo '{ global:'; sed -e 's/$$/;/' $<; echo 'local: *; };') > $@

$(LIB)/libsonym.so: $(O)/libsonym_pic.o $(O)/libsonym.map
	mkdir -p $(LIB)
	$(CC) -shared -nostdlib -o $@ -Wl,-soname,libsonym.so -Wl,--hash-style=gnu \
		-Wl,-O1 -Wl,--version-script=$(O)/libsonym.map $(LIBC)/lib/crti.o \
		$(shell $(CC) -print-file-name=crtbeginS.o) $(O)/libsonym_pic.o \
		-L$(LIBC)/lib -lsonyld -lsonyc $(shell $(CC) -print-libgcc-file-name) \
		$(shell $(CC) -print-file-name=crtendS.o) $(LIBC)/lib/crtn.o
	$(STRIP) $@

clean:
	rm -rf $(SRC) $(OBJ) $(LIB) $(O)/libsonym_pic.o $(O)/libsonym.map

.PHONY: all clean
