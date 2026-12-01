#!/usr/bin/env python3
"""The index of a library's objects that the devkit CP's root file system keeps beside them
(/usr/lib/optinfo/<library>/index), from which the library can be linked again of the
objects a system needs.

    cpoptinfo.py NM LIBRARY OBJECT... > index

One block per object, in the order of the objects' names:

    O <object>
    I <object>    another object that defines a name this one refers to, in the order
                  of the names
    D <name>      a global name it defines that the library exports
    U <name>      a name it refers to that the library itself imports

NM is the target's nm; LIBRARY the linked shared library.
"""
import os
import subprocess
import sys


def names(nm, path, dynamic=False):
    """The (kind, name) pairs nm prints for a file, in its order (by name)."""
    args = [nm, '-D', path] if dynamic else [nm, path]
    out = subprocess.run(args, check=True, capture_output=True, text=True,
                         env=dict(os.environ, LC_ALL='C')).stdout
    pairs = []
    for line in out.splitlines():
        fields = line.split()
        if len(fields) >= 2:
            pairs.append((fields[-2], fields[-1]))
    return pairs


def main():
    nm, library = sys.argv[1], sys.argv[2]
    objects = sorted(sys.argv[3:], key=os.path.basename)
    dynamic = names(nm, library, dynamic=True)
    imports = {name for kind, name in dynamic if kind in 'Uw'}
    exports = {name for kind, name in dynamic if kind not in 'Uw'}
    symbols = {os.path.basename(path): names(nm, path) for path in objects}
    owner = {}
    for path in objects:
        base = os.path.basename(path)
        for kind, name in symbols[base]:
            if kind.isupper() and kind != 'U':
                owner.setdefault(name, base)
    out = []
    for path in objects:
        base = os.path.basename(path)
        out.append('\nO %s\n' % base)
        needed = []
        for kind, name in symbols[base]:
            if kind == 'U' and name in owner and owner[name] not in needed:
                needed.append(owner[name])
        out.extend('I %s\n' % other for other in needed)
        out.extend('D %s\n' % name for kind, name in symbols[base]
                   if kind.isupper() and kind != 'U' and name in exports)
        out.extend('U %s\n' % name for kind, name in symbols[base]
                   if kind == 'U' and name not in owner and name in imports)
    sys.stdout.write(''.join(out))


main()
