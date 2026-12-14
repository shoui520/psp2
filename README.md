# psp2
Reimplementation of system software for PSP2 (PlayStation®Vita).

## Firmwares
This project aims to fully reverse engineer and reimplement these PSP2 firmwares:

| Firmware | Platform | Keyset | Type | Partitions |
| :--- | :--- | :--- | :--- | :--- |
| **4.000.000-DEBUG** | System Debugger | Internal | 3 | `os0`, `slb2` only |
| **3.650.011-TOOL** | Development Kit | External | 3 | Full |
| **3.650.011-CEX** | Retail | External | 3 | Full |

"DEBUG" is our suffix to describe firmware that Sony built with debug flags. (CEX and TOOL are actual names Sony uses for the target platforms of those firmwares).  


The following are out of scope at the moment, but will be added once the full reimplementation of the 3 above is completed:
* **3.650.011-DEX** (Testing Kit)
* **3.740.011-CEX** (Retail)


### What is 4.000.000?
`4.000.000` is a TOOL build with the most verbose information. It is the most valuable reverse engineering base for the kernel. It was taken from a Sony internal system debugger. System debuggers are used for firmware QA testing/engineering.   

Despite the "4" versioning, it is actually a debug build of `3.650.000`, which is actually just 22 days older than `3.650.011` (**3.650.000/4.00**: 2017/02/23, **3.650.011**: 2017/03/17).  

Sony likely built `4.000.000` from *trunk* (they use SVN, so trunk is like "master"), *trunk* is where the latest development happens, and it was pinned at a dummy future SDK version (0x04000000), as opposed to *branches* which they had for each specific firmware/SDK version *release* (e.g., the branch `release_branches/release_03.650` had the source code for 3.65).   
The factory-use factTest (`NGP/kermit/src/application/factTest`) for 3.50 was also built with the dummy SDK version "0x04000000", and it has debug info that other variants do not, which supports the dummy SDK theory.  


## Layout

* `sys/`: kernel, managers, drivers+driver firmware, usermode libraries, TrustZone and deci4p.
* `security/`: CMeP code, such as `os0:sm` modules, `first_loader`, `second_loader` and `secure_kernel`.
* `vsh/`: system software UI, `NPXS*` apps, shell, shell common libraries, etc.
* `third-party-libs-psp2/`: webcore.
* `compat/`: the Vita/ARM-side of PspEmu (`NPXS10028`).
* `sys661/`: ePSP firmware and bootloader (`pcff`, `pcbc`).
* `dtcpip/`: DTCP-IP DRM (`libSceDtcpIp` & `NPXS10080`), used by nasne and torne (Japan only).
* `wp/`: Welcome Park (`NPXS10007`). Preinstallation data.


* `NGP/`: Separate from the System Software. This contains parts relating to firmware for the hardware and factory tests.
    * `abby`: fuel gauge IC firmware
    * `barkley`: motion controller firmware
    * `ernie`: system controller (syscon) firmware
    * `cp`: Development Kit communication processor (Grover)
    * `kermit`: factory tests for the SoC (ARM, Venezia, ePSP)

### Build & Tooling
* `release/`: lists of what each firmware release contains.
* `sys/sdk/target/src/`: SDK libraries modules link (`libsnc`, SNC's runtime).
* `cmake/`, `tools/`, `contrib/`: build scripts, tooling, and pristine upstream code.
* `toolchains/`: the compilers' recipes and `toolchains/libgcc` (the GCC runtime routines LibKernel links).

### Headers

* `sys/internal/include/<component>/`: Internal headers shared across multiple modules, grouped under the owning component (e.g., `<threadmgr/threadcb.h>`, `<sysmem/sysroot.h>`). Headers used by only one component stay inside that component's directory.
* `sys/sdk/target/include/`: Rewritten SDK headers matching Sony's names (`<scetypes.h>`, `<kernel/types.h>`, `<libhmac.h>`, `<kernel/error.h>`) along with standard C headers (`<string.h>`, `<stdint.h>`, etc.).
* `net_ps/include/`: NetBSD kernel headers for `net_ps`, holding the PSP2 `machine/` port and Sony's changes (the rest come unmodified from `contrib/`).
* `cmake/compat/vitasdk/`: Compatibility shims for `vitasdk` user headers. We don't use vitasdk, these are shims only and kept for reference.

### Exports

* Functions use Sony's names where Sony's binaries provide them.
* Unnamed exports use `<Library>_<NID>` (e.g., `SceSysmemForDriver_C94850C9`), with the `vitasdk` name noted in a comment on the declaration.
* `tools/nids/vitasdk.tsv` maps NIDs to `vitasdk` names (e.g., `grep C94850C9 tools/nids/vitasdk.tsv`).


## AI disclosure

This was done using AI models. Mainly Opus 5.5 and Gemini 4 Neon.

## Special Thanks

Thanks to all the people who made this possible:  

Mathieulh: I won't say too much, but this would be literally impossible without him. He's the goat!  

Princess-of-Sleeping: for providing rare PUPs, expertise knowledge and advice. And for providing their own NPDRM reimplementation for this project. ❤️

motoharu-gosuto: for the research on NPDRM, pfs and MSIF years before this. 

CreepNT: VitaLoaderRedux, PSP2 OS research, NID research & cracking methods.  

SKGleba: Research on the kernel bootloaders, MeP and the syscon.

GrapheneCt: ScePaf contributions. IMG DDK drop (PVR_PSP2).

SonicMastr: for the encouragement, and telling me about 4.00.

bythos14: Vita header research, SGX microkernel program disassembly, SceLibG729 contributions. 

xerpi: DSI and IFTU register research  

isage (SarcasticCat): research on GROVER.

TheOfficialFloW: the reason me and you can run unsigned code on the Vita.

Team Molecule (DaveeFTW, yifanlu, ProximaV, xyzz): sceutils, key stuff, did the foundational work on reversing and exploiting the Vita kernel, secure world and CMeP. They were the first ones to hack the Vita.

TeamFAPS (dots-tb, CelesteBlue, Princess-of-Sleeping, LiEnby): sceutils, PSVita-RE tools, key stuff  

olebeck: sceutils fork/cpupdate decryption

Electry: VitaLoaderIDA IDA plugin.

zecoxao: key stuff, dumps, rl78dec, mep-ida, f00ddec and mepf00dldr IDA plugins. 

CBPS discord: for the goldmine of information

wiki.henkaku.xyz contributors.

## Licenses
The ePSP firmware tree includes code from uOFW, which includes code from PSPSDK, which is licensed under the BSD license. For more copyright and license information about uOFW, see [COPYING](https://github.com/uofw/uofw/blob/master/COPYING).

"PlayStation" is a registered trademark of Sony Interactive Entertainment Inc.  
"SONY" is a registered trademark of Sony Group Corporation.  

This is an independent, non-commercial open-source project and is not affiliated with, endorsed by, or sponsored by Sony Interactive Entertainment Inc. or Sony Group Corporation.