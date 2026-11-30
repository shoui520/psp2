# psp2
Reimplementation of system software for PSP2 (PlayStation®Vita).

## Firmwares
This project aims to fully reverse engineer and reimplement these PSP2 firmwares:

* 4.00-DEBUGGER (internal system debugger) (Only `os0` and `slb2` available)
* 3.650.011-TOOL (Development Kit)
* 3.650.011-CEX (retail)
* 3.630.011-DEBUGGER (internal system debugger)

A CEX, TOOL and "debugger" build from 3.6x firmwares were chosen to learn the differences between the platforms.  
The suffix "DEBUGGER" is not official, it's my suffix to describe firmware for internal QA/debugging units. CEX and TOOL names actually appear in the firmware.  

Firmware version 4.00 (arbitrary version bump) is from an SCE internal system debugger unit. It is an SCE internal debug build of 3.650.011 that's a few weeks older. (3.650.011 was built 2017/03/17, 4.00 was built 2017/02/23). It is the best base for reverse engineering as it has the most verbose information out of any 3.6x firmware. Older firmware, such as 3.20, 1.80 and 0.9x prototype firmware also have verbose information, but they are too old as most PSVITA users are using a 3.6x firmware or newer.

3.630.011-DEBUGGER was only chosen as it is an 3.6x internal system debugger firmware with vs0 available.

These are out of scope at the moment, but will be added once the full reimplementation of the above is completed:
* 3.650.011-DEX (Testing Kit)
* 3.74-CEX (retail)

## Layout

* `sys/`: the kernel core and managers, drivers, driver firmware and usermode libraries. Also, TrustZone-only modules and deci4p debug modules
* `security/`: CMeP code, such as *_sm modules, first_loader, second_loader, secure_kernel
* `vsh/`: system software UI, NPXS* apps, shell, shell common libraries, etc.
* `compat/`: the Vita/ARM-side of PspEmu (NPXS10028).
* `sys661/`: ePSP firmware and bootloader (pcff, pcbc)
* `wp/`: Welcome Park (NPXS10007). Always the same across all firmware. 
* `dtcpip/`: DTCP-IP DRM (libSceDtcpIp & NPXS10080), used by nasne and torne (Japan only)
* `ernie/` - the system controller (syscon) firmware
* `cp/` Development Kit communication processor GROVER.
* `barkley/`: motion controller firmware.
* `third-party-libs-psp2/`: webcore
* `release/`: lists of what each firmware release contains.


* Headers: `sys/internal/include/<component>/` holds the interfaces several modules share, under the component that owns them (`<threadmgr/threadcb.h>`, `<sysmem/sysroot.h>`);`sys/sdk/target/include/` the SDK headers we write, under Sony's SDK names (`<scetypes.h>`,`<kernel/types.h>`, `<libhmac.h>`, `<kernel/error.h>`); a header only one component uses sits in that component. What Sony's compilers build reads no vitasdk header: the C library headers are the SDK's (`<string.h>`, `<stdint.h>`, ...) in `sys/sdk/target/include`, and net_ps's NetBSD code reads NetBSD's own kernel headers (`net_ps/include`: the psp2 port's `machine/`and Sony's changes, the rest from `contrib/`). The user code of later roadmap stages, built with vitasdk's toolchain until its SDK headers are written, still reads vitasdk's user headers; `cmake/compat/vitasdk/` holds the shims that complete them.
* `sys/sdk/target/src/`: SDK libraries modules link (`libsnc`, SNC's runtime).
* `cmake/`, `tools/`, `contrib/` (pristine upstream code), 
* `toolchains/` (the compilers' recipes and `toolchains/libgcc`, the GCC runtime routines LibKernel links).
* Exports are called by Sony's names where Sony's binaries give them, otherwise
  `<Library>_<NID>` (`SceSysmemForDriver_C94850C9`). `tools/nids/vitasdk.tsv` lists vitasdk's
  name for each of them (`grep C94850C9 tools/nids/vitasdk.tsv`), and each such declaration
  carries it in a comment.

## Tiers

* T0: Inventoried
* T1: Mapped
* T2: Skeleton generated
* T3: Reimplementation in progress
* T4: Functionally identical
* T5: Byte identical

## AI disclosure

This was done using AI models, mainly: Opus 5.5 and Gemini 4 Neon.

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

isage (SarcasticCat): research on GROVER,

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