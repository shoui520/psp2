Sony's libical 0.48 source package (MPL 1.0 / LGPL 2.1)
=======================================================

Upstream: Sony's published open-source release package for PlayStation Vita,
`libical.zip` (SHA-256
`944695eda3572659ddbb9cdf6e0479751a3a5cd8107905f3d10034f442249c31`), based on
upstream libical 0.48 with Sony's `#ifdef SCE_PLATFORM` adaptations and
`icalstringset` storage backend (`include/icalstringset.h`,
`src/libicalss/icalstringset.c`, `src/libicalss/icalstringsetimpl.h`).

License: dual-licensed under the GNU Lesser General Public License version 2.1
or the Mozilla Public License version 1.0 (license header retained verbatim in
each source and header file).

Kept, unchanged (package path on the right):

| Here | Package |
|---|---|
| `include/libical/*.h` (7 files) | `libical/include/*.h` |
| `src/libical/*.c`, `*.h` (46 files) | `libical/src/libical/` |
| `src/libicalss/icalset.c`, `icalstringset.c`, `icalstringsetimpl.h`, `icalcluster.c`, `icalclusterimpl.h`, `icalgauge.c`, `icalgaugeimpl.h`, `icalssyacc.h` | `libical/src/libicalss/` |

Left out: unused C++ wrappers (`*_cxx.*`, `vcomponent.*`, `icptrholder.h`),
`autogenex/` duplicates, build scripts (`CMakeLists.txt`, `Makefile*`, `*.in`,
`*.cmake`), Windows `vsnprintf` replacements, unused `icalrestriction.c` and MIME/SSPM sources
(`icalmime.c`, `sspm.c`), and unused storage backends (`icalbdbset*`,
`icalcalendar*`, `icalclassify*`, `icalcstp*`, `icaldirset*`, `icalfileset*`,
`icalmessage*`, `icalspanlist*`, `icalsslexer*`, `icalssyacc.c`, `icalssutil*`).

Sony's Vita-specific build configuration, ScePafStdc/libc shims, 1904-epoch
date/time helpers, and `SceIcalMutex` lock guard live with the consuming
modules in `vsh/app/common/src/libical/`.
