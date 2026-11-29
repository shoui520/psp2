/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC086B0..0xBFC086E0)
 * Dummy (null) TTY console device registration
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern void AddDevice();
extern int rom_nop();

struct DeviceControlBlock {
	char *name;
	unsigned int flags;
	unsigned int block_size;
	char *desc;
	int (*init)();
	int (*open)();
	int (*action)();
	int (*close)();
	int (*ioctl)();
	int (*read)();
	int (*write)();
	int (*erase)();
	int (*undelete)();
	int (*firstfile)();
	int (*nextfile)();
	int (*format)();
	int (*chdir)();
	int (*rename)();
	int (*remove)();
	int (*testdevice)();
};

static struct DeviceControlBlock s_dummyTtyDcb = {
	"tty",
	0x00000001,
	0x00000001,
	"CONSOLE",
	rom_nop,
	rom_nop,
	rom_nop,
	rom_nop,
	rom_nop,
	rom_nop,
	rom_nop,
	rom_nop,
	rom_nop,
	rom_nop,
	rom_nop,
	rom_nop,
	rom_nop,
	rom_nop,
	rom_nop,
	rom_nop,
};

void
AddDummyTtyDevice()
{
	AddDevice(&s_dummyTtyDcb);
}
