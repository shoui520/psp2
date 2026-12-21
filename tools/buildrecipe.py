"""Read configured CMake compile recipes without changing compiler defaults."""
from pathlib import Path
import hashlib
import os
import re
import shlex

_SPECIAL_SHELL_RE = re.compile(r'[\'"\\$`|;<>()&*?~]')
_RECIPE_CACHE = {}  # (text_sha, flags_key, cwd_str) -> {Path: argv}

DEFAULT_F = ('-fstack-protector-strong', '-ffreestanding', '-fno-builtin', '-fno-short-enums',
             '-fno-optimize-sibling-calls', '-fno-delete-null-pointer-checks',
             '-fno-section-anchors', '-fno-shrink-wrap')
# FPU options a source sets over the target's -mfpu=neon -mfloat-abi=softfp (half floats: neon-fp16, ieee; libsas: -mfloat-abi=hard)
# a default option and the options it undoes, where they are not -fX and -fno-X
UNDONE_BY = {'-ffreestanding': ('-fhosted',),
             '-fstack-protector-strong': ('-fno-stack-protector', '-fstack-protector', '-fstack-protector-all')}


def _negation(option):
    return '-f' + option[5:] if option.startswith('-fno-') else '-fno-' + option[2:]


FPU_OPTIONS = ('-mfpu=', '-mfp16-format=', '-mfloat-abi=')
DEFAULT_FPU = ('-mfpu=neon', '-mfloat-abi=softfp')


def read_flags(path):
    return dict(line.split(' = ', 1) for line in path.read_text().splitlines()
                if ' = ' in line and not line.startswith('#'))


def _fast_split(command):
    """Exact shlex.split equivalent, avoiding character-by-character Shlex lexer when no shell metachars appear."""
    if not _SPECIAL_SHELL_RE.search(command):
        return command.split()
    return shlex.split(command)


def compile_recipes(text, flags, cwd):
    """Return object -> argv, expanding flags while retaining option order."""
    cwd_p = Path(cwd)
    cwd_str = str(cwd_p.resolve())
    cache_key = (
        hashlib.sha1(text.encode('utf-8', 'surrogateescape')).hexdigest(),
        tuple(sorted(flags.items())),
        cwd_str,
    )
    cached = _RECIPE_CACHE.get(cache_key)
    if cached is not None:
        return dict(cached)
    out = {}
    flag_items = [(' $(' + k + ')', ' ' + v) for k, v in flags.items()]
    raw_items = [('$(' + k + ')', v) for k, v in flags.items()]
    for line in text.splitlines():
        if not line.startswith('\t') or ' -c ' not in line:
            continue
        command = line.strip()
        if '$(' in command:
            for pat, val in raw_items:
                if pat in command:
                    command = command.replace(pat, val)
        if '&&' in command:
            parts = command.split('&&')
            argv = _fast_split(parts[-1]) if all(not _SPECIAL_SHELL_RE.search(p) for p in parts) else None
            if argv is None:
                argv = shlex.split(command)
                if '&&' in argv:
                    argv = argv[argv.index('&&') + 1:]
        else:
            argv = _fast_split(command)
        if '-c' not in argv or '-o' not in argv:
            continue
        o_tok = argv[argv.index('-o') + 1]
        out[Path(os.path.normpath(os.path.join(cwd_str, o_tok)))] = argv
    if len(_RECIPE_CACHE) > 64:
        _RECIPE_CACHE.clear()
    _RECIPE_CACHE[cache_key] = out
    return dict(out)


def instruction_mode(argv):
    """Honor explicit GCC mode options; absent options retain our Thumb default."""
    modes = [word[2:] for word in argv if word in ('-marm', '-mthumb')]
    return modes[-1] if modes else 'thumb'


def compile_options(argv):
    """Options consumed by the Sony compiler wrapper, in configured order."""
    # Skip `python3 -I .../sonycc.py snc <cc>` launcher tokens so Python's -I isn't read as an include flag.
    start = 0
    for i, x in enumerate(argv):
        if x.endswith('sonycc.py') and i + 2 < len(argv):
            start = i + 3
            break
    argv = argv[start:]
    opts = [x for x in argv if re.fullmatch(r'-O(?:[0-3sg]|fast)', x)]
    includes = []
    for i, x in enumerate(argv):
        if x == '-I' and i + 1 < len(argv):
            includes.append('-I' + argv[i + 1])
        elif x.startswith('-I') and len(x) > 2:
            includes.append(x)
        elif x in ('-isystem', '-include') and i + 1 < len(argv):
            includes += argv[i:i + 2]
    # SNC's own options (MODULE_COMPILE_OPTIONS) and the -f options that differ from the
    # defaults; a default -f option that undoes an earlier one (a source's -fno-builtin
    # after its module's -fbuiltin) is kept, so the configured order decides
    def undoes(x):
        return any(e in UNDONE_BY.get(x, (_negation(x),)) for e in extra)
    extra = []
    for x in argv:
        if (x.startswith('-f') and (x not in DEFAULT_F or undoes(x)) or
                x.startswith(FPU_OPTIONS) and x not in DEFAULT_FPU or
                x.startswith('--param=') or
                x.startswith('-X') or x.startswith('-Wf,') or x == '-Tp'):
            extra.append(x)
    return dict(defines=[x for x in argv if x.startswith('-D')],
                includes=includes,
                opt=opts[-1] if opts else '-O2',
                extra=extra,
                mode=instruction_mode(argv))


def source_options(cmake, cwd, source):
    name = source.name
    text = '\n'.join(line for line in (cmake / 'build.make').read_text().splitlines()
                     if line.startswith('\t') and ' -c ' in line and name in line)
    recipes = compile_recipes(text, read_flags(cmake / 'flags.make'), cwd)
    matches = [compile_options(argv) for argv in recipes.values()
               if (cwd / argv[argv.index('-c') + 1]).resolve() == source.resolve()]
    if matches and any(value != matches[0] for value in matches[1:]):
        raise ValueError(f'conflicting configured compile options for {source}')
    if not matches:
        raise ValueError(f'no configured compile recipe for {source}')
    return matches[0]


def source_mode(cmake, cwd, source):
    return source_options(cmake, cwd, source)['mode']
