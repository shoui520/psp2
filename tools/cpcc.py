#!/usr/bin/env python3
"""Sony CE Linux's GCC as a package's own build calls it, over the CP's C library.

  cpcc.py GCC-ARGUMENTS...

A package built by its own makefiles (OpenSSL) calls one compiler command for compiling
and linking. This is that command for the devkit Communication Processor: the compiler
with libsonyc's headers in place of a C library's, and a link made the way the CP's
libraries and programs are linked (libsonyc's start files, libsonyc.so, the compiler's
static and shared runtime, libsonydl for -ldl, /lib/libsonyld.so as a program's
interpreter).

Environment:
  CP_CC      the compiler (arm-sony-linux-gnueabi-dev-gcc)
  CP_LIBC    libsonyc's build output (include/, lib/)
  CP_LIBGCC  the static runtime, libgcc.a, of the shared runtime's build
  CP_GCC_S   the shared runtime, libsonygcc_s.so.1
  CP_DL      libsonydl.so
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

    libgcc = os.environ['CP_LIBGCC']
    gcc_s = ['-Wl,--as-needed', os.environ['CP_GCC_S'], '-Wl,--no-as-needed']
    rest = []
    for arg in args:
        if arg in ('-ldl', '-lsonydl'):
            rest.append(os.environ['CP_DL'])
        elif arg != '-lc':
            rest.append(arg)
    shared = '-shared' in args
    start = [libc + '/lib/crti.o', file_name(cc, 'crtbeginS.o' if shared else 'crtbegin.o')]
    end = [file_name(cc, 'crtendS.o' if shared else 'crtend.o'), libc + '/lib/crtn.o']
    if not shared:
        start.insert(0, libc + '/lib/crt1.o')
        rest.append('-Wl,-dynamic-linker,/lib/libsonyld.so')
    os.execv(cc, [cc, '-nostdlib', '-Wl,--hash-style=gnu', '-Wl,-rpath-link,' + libc + '/lib']
             + start + includes + rest + [libgcc] + gcc_s
             + ['-L' + libc + '/lib', '-lsonyc', libgcc] + end)


if __name__ == '__main__':
    main()
