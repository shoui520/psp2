# psp2
Reimplementation of system software for PSP2 (PlayStation®Vita).

## Firmwares
This project aims to fully reverse engineer and reimplement these PSP2 firmwares:

| Firmware | Platform | Available Partitions |
| :--- | :--- | :--- |
| **4.00-DEBUGGER** | Internal system debugger | `os0`, `slb2` only |
| **3.650.011-TOOL** | Development Kit | Full |
| **3.650.011-CEX** | Retail | Full |
| **3.630.011-DEBUGGER** | Internal system debugger | Full |

To study the differences between the platforms, CEX, TOOL, and "debugger" builds from 3.6x firmwares were chosen as reverse-engineering targets.  
The suffix "DEBUGGER" is this project's suffix to describe firmware used by Sony for internal QA/debugging. The "CEX" and "TOOL" names are official and actually appear in the PSP2 operating system.

The firmware version 4.00 (an arbitrary version bump, it's not newer than 3.74) is from an SCE internal system debugger unit. It is an internal debug build of 3.650.011 that's a few weeks older (`3.650.011-TOOL` was built 2017/03/17, `4.00` was built 2017/02/23). It is the best base for reverse engineering as it has the most verbose information out of any 3.6x firmware.   
Older firmware, such as 3.20, 1.80 and 0.9x prototype firmware also have verbose information, but they are too old as most PSVITA users are using a 3.6x firmware or newer.

The 3.630.011-DEBUGGER firmware was only chosen as it is a 3.6x internal system debugger firmware with vs0 available, to study internal system debugger / QA testing unit VSH differences, if any.

The following are out of scope at the moment, but will be added once the full reimplementation of the above is completed:
* **3.650.011-DEX** (Testing Kit)
* **3.74-CEX** (retail)

## Layout

* `sys/`: the kernel core and managers, drivers, driver firmware and usermode libraries. Also, TrustZone-only modules and deci4p debug modules.
* `security/`: CMeP code, such as `*_sm` modules, `first_loader`, `second_loader`, `secure_kernel`.
* `vsh/`: system software UI, `NPXS*` apps, shell, shell common libraries, etc.
* `third-party-libs-psp2/`: webcore.
* `compat/`: the Vita/ARM-side of PspEmu (`NPXS10028`).
* `sys661/`: ePSP firmware and bootloader (`pcff`, `pcbc`).
* `dtcpip/`: DTCP-IP DRM (`libSceDtcpIp` & `NPXS10080`), used by nasne and torne (Japan only).
* `barkley/`: motion controller firmware.
* `cp/`: Development Kit communication processor GROVER.
* `wp/`: Welcome Park (`NPXS10007`). Always the same across all firmware.
* `ernie/`: the system controller (syscon) firmware.

### Build & Tooling
* `release/`: lists of what each firmware release contains.
* `sys/sdk/target/src/`: SDK libraries modules link (`libsnc`, SNC's runtime).
* `cmake/`, `tools/`, `contrib/`: build scripts, tooling, and pristine upstream code.
* `toolchains/`: the compilers' recipes and `toolchains/libgcc` (the GCC runtime routines LibKernel links).

### Headers

* **`sys/internal/include/<component>/`** — Internal headers shared across multiple modules, grouped under the owning component (e.g., `<threadmgr/threadcb.h>`, `<sysmem/sysroot.h>`). Headers used by only one component stay inside that component's directory.
* **`sys/sdk/target/include/`** — Rewritten SDK headers matching Sony's names (`<scetypes.h>`, `<kernel/types.h>`, `<libhmac.h>`, `<kernel/error.h>`) along with standard C headers (`<string.h>`, `<stdint.h>`, etc.).
* **`net_ps/include/`** — NetBSD kernel headers for `net_ps`, holding the PSP2 `machine/` port and Sony's changes (the rest come unmodified from `contrib/`).
* **`cmake/compat/vitasdk/`** — Compatibility shims for `vitasdk` user headers. Targets built with Sony's compilers never include `vitasdk` headers.

### Exports

* Functions use Sony's names where Sony's binaries provide them.
* Unnamed exports use `<Library>_<NID>` (e.g., `SceSysmemForDriver_C94850C9`), with the `vitasdk` name noted in a comment on the declaration.
* `tools/nids/vitasdk.tsv` maps NIDs to `vitasdk` names (e.g., `grep C94850C9 tools/nids/vitasdk.tsv`).

## Tiers

* T0: Inventoried
* T1: Mapped
* T2: Skeleton generated
* T3: Reimplementation in progress
* T4: Functionally identical
* T5: Byte identical

## AI disclosure

This was done using AI models. Mainly Opus 5.5 and Gemini 4 Neon.

## Special Thanks

Thanks to all the people who made this possible:  

Mathieulh: I won't say too much, but this would be literally impossible without him. He's the goat!  

Princess-of-Sleeping: for providing rare PUPs, expertise knowledge and advice. And for providing their own NPDRM reimplementation for this project. ❤️

motoharu-gosuto: for the research on NPDRM, pfs and MSIF years before this. 

CreepNT: VitaLoaderRedux, NID research & cracking methods.  

SKGleba: Research on the kernel bootloaders, MeP and the syscon.

GrapheneCt: ScePaf contributions. IMG DDK drop (PVR_PSP2).

SonicMastr: for the encouragement, and telling me about 4.00.

bythos14: Vita header research, SGX PDS program disassembly, SceLibG729 contributions.

isage (SarcasticCat): research on GROVER.

TheOfficialFloW: the reason me and you can run unsigned code on the Vita.

Team Molecule (DaveeFTW, yifanlu, ProximaV, xyzz): did the foundational work on reversing and exploiting the Vita kernel, secure world and CMeP. They were the first ones to do it. 

TeamFAPS (dots-tb, CelesteBlue, Princess-of-Sleeping, LiEnby): sceutils, RE tools, key stuff  

olebeck: cpupdate decryption

Electry: VitaLoaderIDA IDA plugin.

zecoxao: key stuff, rl78dec, mep-ida, f00ddec and mepf00dldr IDA plugins. 

CBPS discord: for the goldmine of information

wiki.henkaku.xyz contributors.



## Licenses
The ePSP firmware tree includes code from uOFW, which includes code from PSPSDK, which is licensed under the BSD license. For more copyright and license information about uOFW, see [COPYING](https://github.com/uofw/uofw/blob/master/COPYING).

"PlayStation" is a registered trademark of Sony Interactive Entertainment Inc.  
"SONY" is a registered trademark of Sony Group Corporation.  

This is an independent, non-commercial open-source project and is not affiliated with, endorsed by, or sponsored by Sony Interactive Entertainment Inc. or Sony Group Corporation.