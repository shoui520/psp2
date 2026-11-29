/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC0D4F0..0xBFC0D570)
 * GetSystemInfo(index) BIOS query table.
 */

extern char g_romVersionShort[];

static short sys_info_table[15] = {
	0, 0, 0, 0, 0, 0, 0, 1024,
	0, 512, 0, 0, 1, 1, 1
};

int GetSystemInfo(int index)
{
	int ret = 0;

	switch (index) {
	case 0:
	case 1:
		ret = ((int *)0xbfc00100)[index];
		break;
	case 2:
		ret = (int)g_romVersionShort;
		break;
	case 5:
		ret = (*(int *)0x60) << 10;
		break;
	case 3:
	case 4:
	case 6:
	case 7:
	case 8:
	case 9:
	case 10:
	case 11:
	case 12:
	case 13:
	case 14:
		ret = sys_info_table[index];
		break;
	}
	return ret;
}
