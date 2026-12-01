#!/usr/bin/env python3
"""Sony CE Linux's GCC as a package's own build calls it, over the CP's C library.

  cpcc.py GCC-ARGUMENTS...

A package built by its own makefiles (OpenSSL) calls one compiler command for compiling
and linking. This is that command for the devkit Communication Processor: the compiler
with libsonyc's headers in place of a C library's, and a link made the way the CP's
libraries and programs are linked (libsonyc's start files, libsonyc.so, the compiler's
static and shared runtime, libsonydl for -ldl, libsonycrypt for -lcrypt, libsonym for -lm,
/lib/libsonyld.so as a program's interpreter).

Environment:
  CP_CC      the compiler (arm-sony-linux-gnueabi-dev-gcc)
  CP_LIBC    libsonyc's build output (include/, lib/)
  CP_LIBGCC  the static runtime, libgcc.a, of the shared runtime's build
  CP_GCC_S   the shared runtime, libsonygcc_s.so.1
  CP_DL      libsonydl.so
  CP_CRYPT   libsonycrypt.so (where the package links -lcrypt)
  CP_M       libsonym.so (where the package links -lm)
  CP_START   the folder of crt1.o, crti.o and crtn.o, where they are not CP_LIBC/lib's
             (the start files another build of the compiler made)
"""
import os
import subprocess
import sys


def file_name(cc, what):
    return subprocess.run([cc, '-print-file-name=' + what], capture_output=True,
                          text=True, check=True).stdout.strip()


def main():
    cc = os.environ['CP_CC']
    libc = os.environ['CP_LIBC']
    args = sys.argv[1:]
    # libsonyc's headers first: its wchar_t and stddef types are the library's own
    includes = ['-nostdinc', '-isystem', libc + '/include',
                '-isystem', file_name(cc, 'include')]
    if any(arg in ('-c', '-E', '-S', '-M', '-MM') for arg in args):
        os.execv(cc, [cc] + includes + args)
    if '-r' in args or '-nostdlib' in args:	# a link the package arranges itself
        os.execv(cc, [cc] + args)

    libgcc = os.environ['CP_LIBGCC']
    gcc_s = ['-Wl,--as-needed', os.environ['CP_GCC_S'], '-Wl,--no-as-needed']
    names = {'-ldl': 'CP_DL', '-lsonydl': 'CP_DL', '-lcrypt': 'CP_CRYPT', '-lm': 'CP_M'}
    rest = []
    for arg in args:
        if arg in names:
            rest.append(os.environ[names[arg]])
        elif arg != '-lc':
            rest.append(arg)
    shared = '-shared' in args
    files = os.environ.get('CP_START', libc + '/lib')
    start = [files + '/crti.o', file_name(cc, 'crtbeginS.o' if shared else 'crtbegin.o')]
    end = [file_name(cc, 'crtendS.o' if shared else 'crtend.o'), files + '/crtn.o']
    if not shared:
        start.insert(0, files + '/crt1.o')
        rest.append('-Wl,-dynamic-linker,/lib/libsonyld.so')
    os.execv(cc, [cc, '-nostdlib', '-Wl,--hash-style=gnu', '-Wl,-rpath-link,' + libc + '/lib']
             + start + includes + rest + [libgcc] + gcc_s
             + ['-L' + libc + '/lib', '-lsonyc', libgcc] + end)


if __name__ == '__main__':
    main()
