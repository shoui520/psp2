# libsonycrypt: the password hashing library of the CP's root file system
# (/lib/libsonycrypt.so: crypt, encrypt, setkey), NetBSD 3.1's libcrypt
# (contrib/cp/netbsd-3.1/lib/libcrypt) as Sony built it: crypt.c, md5crypt.c and util.c
# alone, so crypt() knows the DES schemes and MD5 ("$1$") and hands every other "$" setting
# to MD5 (netbsd-3.1-libsonycrypt.patch takes the Blowfish and SHA1 schemes out of its
# switch), with the C library's md5c.o linked in, since libsonyc.so exports no MD5 function.
# Compiled and linked as libsonyc is (../libsonyc/Makefile): a function to a section, one
# relocatable link of the objects in the library's order, then the shared link between the
# start files, exporting the three names (libsonycrypt.exports), against the dynamic
# linker's library and the C library, stripped.
#
#   make -C cp/lib/libsonycrypt CROSS_COMPILE=<prefix> [O=<output>] [LIBC=<libsonyc's output>]
#
# LIBC is ../libsonyc's output folder, built first (headers, startfiles, objects, library).

R := $(abspath $(CURDIR)/../../../..)
O ?= $(R)/build-cp/libsonycrypt
LIBC ?= $(R)/build-cp/libsonyc
NETBSD := $(R)/contrib/cp/netbsd-3.1
SRC := $(O)/src
OBJ := $(O)/obj
LIB := $(O)/lib

CC := $(CROSS_COMPILE)gcc
LD := $(CROSS_COMPILE)ld
STRIP := $(CROSS_COMPILE)strip

# the C library's flags (its definitions too: the objects come out nearest the library's)
CFLAGS := -O2 -fPIC -fno-omit-frame-pointer -ffunction-sections -nostdinc \
	-isystem $(LIBC)/include \
	-isystem $(shell $(CC) -print-file-name=include) \
	-D_LIBC -DLIBC_SCCS -D_REENTRANT -DINET6 -Wwrite-strings

SOURCES := crypt.c md5crypt.c util.c
# the library's object order
OBJECTS := $(addprefix $(OBJ)/,$(SOURCES:.c=.o)) $(LIBC)/obj/md5c.o

all: $(LIB)/libsonycrypt.so

# the pristine files copied over whatever an earlier run patched, then Sony's change
$(SRC)/.patched: netbsd-3.1-libsonycrypt.patch
	mkdir -p $(SRC)/lib
	cp -a $(NETBSD)/lib/libcrypt $(SRC)/lib/
	cd $(SRC) && patch -s --strip=1 < $(CURDIR)/netbsd-3.1-libsonycrypt.patch
	touch $@

$(OBJ)/%.o: $(SRC)/.patched
	mkdir -p $(OBJ)
	cd $(SRC)/lib/libcrypt && $(CC) $(CFLAGS) -I. -c $*.c -o $@

$(O)/libsonycrypt_pic.o: $(OBJECTS)
	$(LD) -r -o $@ $(OBJECTS)

$(O)/libsonycrypt.map: libsonycrypt.exports
	mkdir -p $(O)
	(echo '{ global:'; sed -e 's/$$/;/' $<; echo 'local: *; };') > $@

$(LIB)/libsonycrypt.so: $(O)/libsonycrypt_pic.o $(O)/libsonycrypt.map
	mkdir -p $(LIB)
	$(CC) -shared -nostdlib -o $@ -Wl,-soname,libsonycrypt.so -Wl,--hash-style=gnu \
		-Wl,-O1 -Wl,--version-script=$(O)/libsonycrypt.map $(LIBC)/lib/crti.o \
		$(shell $(CC) -print-file-name=crtbeginS.o) $(O)/libsonycrypt_pic.o \
		-L$(LIBC)/lib -lsonyld -lsonyc $(shell $(CC) -print-libgcc-file-name) \
		$(shell $(CC) -print-file-name=crtendS.o) $(LIBC)/lib/crtn.o
	$(STRIP) $@

clean:
	rm -rf $(SRC) $(OBJ) $(LIB) $(O)/libsonycrypt_pic.o $(O)/libsonycrypt.map

.PHONY: all clean
