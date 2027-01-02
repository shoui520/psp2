# psp2
Reimplementation of the PSP2 (PlayStation®Vita) system software.

## Firmwares
This project aims to fully reverse engineer and reimplement these PSP2 firmwares:

| Firmware | Platform | Keyset | Type | Partitions |
| :--- | :--- | :--- | :--- | :--- |
| **4.000.000-DEBUG** | Development Kit (QAF) | Internal | 3 | `os0`, `slb2` only |
| **3.650.011-TOOL** | Development Kit | External | 3 | Full |
| **3.650.011-CEX** | Retail | External | 3 | Full |

"DEBUG" is our suffix to describe firmware that Sony built with debug flags. (CEX and TOOL are actual names Sony uses for the target platforms of those firmwares).  

The following are out of scope at the moment, but will be added once the full reimplementation of the three above is completed:
* **3.650.011-CEX_FOR_TOOL** (Retail VSH for Development Kit (Internal))
* **3.650.011-DEX** (Testing Kit)
* **3.740.011-CEX** (Retail)


### What is 4.000.000?
`4.000.000` is a TOOL debug build. It has the most verbose information in its binaries, which makes it the most valuable reverse engineering base for the kernel.  
It was taken from Sony internal PDEL Development Kit system debugger unit. System debuggers are Development Kits using the 'Internal' keyset and with QA flags (QAF) set. There is otherwise no hardware difference between an external Development Kit and one Sony used for internal firmware QA. The particular internal system debugger unit 4.000.000 was taken from had 4.000.000 in its inactive bank, and was running 3.650.000-I CEX_FOR_TOOL.  
Despite the "4" versioning, 4.000.000 is just a debug build of `3.650.000`, which is only 22 days older than `3.650.011` (**3.650.000/4.00**: `2017/02/23`, **3.650.011**: `2017/03/17`).  

Sony likely built `4.000.000` from *trunk* (they use SVN, so *trunk* is like "master"). *Trunk* is where the latest development happens and was probably pinned at a dummy future SDK version (`0x04000000`), as opposed to *branches* for each specific firmware/SDK *release* (e.g., `release_branches/release_03.650` for 3.65). So at the time it was built, `trunk` was at 3.650.000.    
The factory-use factTest (`NGP/kermit/src/application/factTest`) for 3.50 was also built with the dummy SDK version `0x04000000`, and it has debug info that other variants do not, which supports the dummy trunk SDK theory.  

4.000.000 was built at the exact same time as 3.650.000-I CEX_FOR_TOOL. CEX_FOR_TOOL builds are only ever used internally, it's known that Sony used them for debugging Retail-only features (etc., PspEmu, PS Store). I theorize that the majority of testing and development happened using the CEX_FOR_TOOL firmware. CEX_FOR_TOOL firmwares were also the only build type that has had `trunk` repository paths in the [PUP database](http://pups.corcovado.info/). A few other "golden PUPs" before 4.000.000 also were known for verbose info useful for reverse engineering: 0.990.030, 1.800.030, 3.200.010.   


## Layout

* `sys/`: kernel (`sys/internal/kernel/src/`), drivers and target DECI4P (`sys/internal/driver/src/`, `sys/internal/driver/src/dfmgr/`), usermode libraries (`sys/internal/usermode/src/`, including `crt/`), TrustZone (`sys/internal/secure/`), and host/CP DECI (`sys/internal/deci/`).
* `security/`: CMeP code, such as `os0:sm` modules, `first_loader`, `second_loader` and `secure_kernel`.
* `ssl/`: RSA BSAFE MES 3.2.1 (`ssl/mes3.2.1/{CRYPTOCME,MES}`).
* `vsh/`: system software UI (`vsh/paf/`, `vsh/browsercore/psp2/`, `vsh/lowlayer/`, `vsh/cdlg/src/`, `vsh/app/`, and `vsh/app/common/{include,src,resource}/`), with each app/plugin/dialog owning its own `resource/` directory for PAF RCO XMLs and locales.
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
* `release/`: lists of what each firmware release contains (`<FW>.list`, `modules.tsv`, and `resources.tsv`).
* `sys/sdk/target/src/`: Sony SDK static libraries modules link (`base64`, `deflt`, `fpu`, `heap`, `hmac`, `md5`, `mt19937`, `scepng`, `sfmt*`, `sha*`).
* `cmake/`, `tools/`, `contrib/`: build scripts, tooling, and pristine upstream code.
* `toolchains/`: the compilers' recipes, `toolchains/libgcc` (GCC runtime), and `toolchains/libsnc` (SNC runtime).

### Headers

* `sys/internal/include/`: Internal headers shared across multiple modules, organized by Sony subsystem (`kernel/`, `kernel/sysmem/`, `driver/`, `sbl/`, `graphics/gxm/`, `dtrace/`, `libkernel/`, `font/`, and root headers). Kernel-to-kernel private headers live in `sys/internal/kernel/src/include/`; component-private headers stay inside their component folder.
* `sys/sdk/target/include/` & `sys/sdk/target/include_common/`: Rewritten SDK headers matching Sony's names (`<scetypes.h>`, `<kernel/types.h>`, `<libhmac.h>`, `<kernel/error.h>`) along with standard C headers (`<string.h>`, `<stdint.h>`, etc.).
* `vsh/lowlayer/include/`, `vsh/paf/internal/include/`, `vsh/app/common/include/`: Shared VSH internal headers.
* `sys/internal/kernel/src/net_ps/include/`: NetBSD kernel headers for `net_ps`, holding the PSP2 `machine/` port and Sony's changes (the rest come unmodified from `contrib/`).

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