i2c-tools 3.0.0: eepromer's eeprom.c
====================================

The devkit Communication Processor's root file system has /etc/eeprom/eeprom, the `eeprom`
program of lm-sensors' and i2c-tools' eepromer folder (its messages: "I can only write
MAX_BYTES bytes at a time!", the "**WARNING**" text about the IBM ThinkPad), with two
changes of Sony's. It writes the USB hub's configuration EEPROM over /dev/i2c-0.

Upstream: i2c-tools, `eepromer/eeprom.c` at the tag v3.0.0 (git.kernel.org,
utils/i2c-tools/i2c-tools.git; sha256
5b51943a3d66af82ed0c4f314d66ec1c5d3964a6945ea463e651f46f13735327). The file is the same at
v3.0.3 and v3.1.0; which release Sony took it from is not known. File unchanged.

Kept: `eepromer/eeprom.c`. Left out: every other file of the release.

Built by the root file system's build (`cp/rootfs/Makefile`, `eeprom`) with Sony's changes
(`cp/rootfs/etc/eeprom/i2c-tools-3.0.0-eeprom-sce.patch`) and the user-space
`<linux/i2c-dev.h>` of SCEI's i2c program (`sys/internal/deci/driver/i2c/cp/i2c-dev.h`):
the program's code and data are the original's bytes.

License: the file places itself in the public domain (its first comment).
