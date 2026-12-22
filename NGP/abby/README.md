# NGP/abby — PS Vita Battery IC (TI bq27520 / CoolRISC-816) Firmware

Clean C + assembly reimplementation of **Abby** (PS Vita Battery Management IC, codename `BIC`, Texas Instruments **bq27520**, Device Type `0x0520`, Hardware Revisions `0x00A3` / `0x00A9`) built from first-principles reverse engineering of all three shipped firmware revisions.

## Firmware Variants (`ABBY_FW`)

One unified source tree builds all three firmware versions used across PS Vita FAT, late-FAT, and Slim standalone Abby hardware:

| Macro (`ABBY_FW`) | FW Version | Header Word (`0x0010`) | HW Rev | Data Flash | Shipped Delta vs Previous |
|---|---:|---|---:|---:|---|
| `0x0413` | `v0413` | `0x3F0413` | `0x00A3` | `0x004A` | Baseline FAT bq27520 Impedance Track II firmware |
| `0x0414` | `v0414` | `0x3F0414` | `0x00A3` | `0x004C` | `gauge_save_cycle_data()` (`0x0C02`) mirrors 2-byte `CycleCount` to Data Flash `0x4282` |
| `0x0416` | `v0416` | `0x3F0416` | `0x00A9` | `0x004E` | PS Vita Slim standalone Abby (`bq27520-G4`, Mask ROM `>= 0x0802`): boot ROM version gate (`0x8021`), extended ROM helpers (`0x8048..0x8068`), hardcoded task descriptors, **dual battery profile** Data Flash (`profiles[2]` at `0x40CD`/`0x4176` with delta-encoded OCV, 12-bit packed dOCV, and 19-byte delta-compressed Ra tables + 4 active Ra slots `0x4300..0x437F`), `Control()` `0x0006` (`ROM_VERSION`) / `0x000E` (`CHEM_A`) / `0x000F` (`CHEM_B`) / `0x0022` (`WRITE_IF_CRC`), `0xA8 -> 0xA9` HW rev remap, 32-byte `ManufacturerInfo`, SHA-1 HMAC key removed |

## Hardware & Memory Map

- **CPU Core**: EM Microelectronic **CoolRISC-816** (24-bit Instruction Flash words, 16-bit pointers/ints, big-endian RAM, native 32-bit TI F4 floating-point math helpers in Mask ROM).
- **Instruction Flash (`0x0000..0x3FFF`)**: `16,384 x 24-bit` words (`49,152` bytes; blank word `0x3FFFFF`).
  - `0x0000..0x0014`: Vector table (`RESET`, `IN1`, `ADC/CC`, `Timer/Comm`, `Wake`, plus TI boot/version header words).
  - `0x0015..0x3FFF`: Application `.text` and `.text_init` copy-init stub.
- **Mask ROM (`0x8004..0x8046`)**: 40 TI ROM entry points declared in `rom_bq27520.syms` (bsl, I2C comm engine, Data Flash byte/row programming, SHA-1 HMAC, integer/F4 math, fixed-point polynomial/interpolation helpers).
- **RAM (`0x0000..0x03FF`, 1,024 bytes)**:
  - `0x0015..0x008F`: Fast Page-0 `.page0_data` / `.page0_bss` (scheduler TCBs, ISR state, monitor flags).
  - `0x0090..0x0097`: Reserved for Mask ROM I2C communication mailbox (`ROM_COMM_WAKE_FLAG`, `ROM_I2C_WORD_HI`, `ROM_I2C_CMD_REG`, `ROM_I2C_RW_FLAG`).
  - `0x0098..0x029F`: Standard `.data` / `.bss` / `.rodata` (`std_cmd_regs_t`, `ext_cmd_buf_t`, calibration buffers, OCV/DOD mirrors).
  - `0x02A0..0x03FF`: Cooperative/preemptive RTOS task stacks (`352` bytes).
- **Data Flash (`0x4000..0x43FF`, 1,024 bytes / 26 subclasses)**:
  - `0x4000..0x42FE`: Factory calibration, ChemID `0x0162` 40-point OCV + dOCV/dT curves, Ra0/Ra1 impedance tables, IT config, protection thresholds, SHA-1 keys, and config strings (`bq27520`).
  - `0x4300..0x437F`: Active `Ra0` (`SC 0x5B`) and `Ra1` (`SC 0x5D`) impedance grid rows.
  - `0x4380..0x43BF`: Power-loss-safe row backup buffer (row 29).
  - `0x43C0..0x43FF`: Write-wear metadata & integrity counter row (row 30).
- **SFRs (`0x8013..0x80B0`)**: 31 hardware registers covering I2C, Integrating Coulomb Counter, ADC mux, clock trim, watchdog, GPIOs (`BAT_DET`, `BAT_GD`, `BAT_LOW`, thermistor pull-up), and interrupt/sleep control.

## Repository Layout

- `rom_bq27520.syms` — All 40 TI Mask ROM entry symbols (`0x8004..0x8046`)
- `include/types.h` — CoolRISC-816 / host-build portable types and endian helpers
- `include/config.h` — Firmware macro switch (`0x0413` / `0x0414`) & memory geometry
- `include/sfr.h` — Hardware SFR register & bitfield definitions
- `include/rom_api.h` — Mask ROM API declarations & Page-0 comm mailbox registers
- `include/dataflash.h` — Packed 1024-byte `df_image_t` layout & Flash API
- `include/scheduler.h` — 4-task RTOS TCBs, task IDs, mutexes, atomic helpers
- `include/i2c.h` — Standard/Extended I2C register banks, `Control()` subcommands, security states
- `include/gauge.h` — Cross-module gauging, calibration, protection, and IT interfaces
- `src/vectors.s` — Interrupt vector table, boot zeroing, sleep prep, scheduler switch/yield, ISRs
- `src/boot.c` — Cold boot/wake initialization, normal (`4` tasks) & calibration (`3` tasks) launch, mutex/atomic helpers
- `src/dataflash.c` — Row-atomic Data Flash writer, dirty-write recovery, IF CRC32 verification, `26`-subclass lookup
- `src/i2c_comm.c` — Normal & calibration I2C callbacks, `Control()` dispatcher, Unseal/Full-Access/SHA-1 HMAC auth, BlockData checksums
- `src/adc_cal.c` — Factory calibration state machine, thermistor polynomial evaluation, ADC/CC sampling, fixed-point/linreg helpers
- `src/monitor.c` — Battery insertion/removal detection, IIR current/power filtering, OV/UV/OT/CHG-inhibit protections, Sleep/Hibernate FSM
- `src/gauge.c` — Gas gauging task, taper charge termination, cycle counting (including `v0414` `0x4282` mirror), SoC/SoH/TTE/AtRate computation
- `src/impedance_track.c` — OCV/DOD piecewise LUT with dOCV thermal compensation, Ra grid Arrhenius scaling, CC/CP quadratic IR voltage solver, Qmax learning
- `src/df_image.c` — Host C generator outputting the exact 1,024-byte Data Flash image
- `Makefile` — Builds both `v0413` and `v0414` (`if.bin`, `df.bin`, `.bqfs`, `.dffs`)

## Toolchain & Building

Requires the CoolRISC-816 GCC 4.4.7 compiler (`toolchains/build-c816-gcc.sh`, wrapped by `tools/c816cc.sh`) and Python toolchain utilities (`tools/as816.py`, `tools/ld816.py`, `tools/bqfs.py`):

```sh
make -C NGP/abby clean all verify
```

Per-version outputs are generated under `NGP/abby/build/v0413/`, `NGP/abby/build/v0414/`, and `NGP/abby/build/v0416/`:
- `if.bin` (49,152 B Instruction Flash image)
- `df.bin` (1,024 B Data Flash image)
- `abby_v0413.bqfs` / `abby_v0414.bqfs` / `abby_v0416.bqfs` (full IF + DF TI FlashStream)
- `abby_v0413.dffs` / `abby_v0414.dffs` / `abby_v0416.dffs` (DF + boot rows FlashStream)
