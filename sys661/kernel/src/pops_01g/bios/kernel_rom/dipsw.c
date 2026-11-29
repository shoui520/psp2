/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC086E0..0xBFC08720)
 * DIP switch diagnostic helper (development hardware).
 */

extern int printf(char *fmt, ...);

int get_dip_switch(void)
{
	return *(unsigned char *)0;
}

void print_dip_switch(int unused)
{
	printf("DIP SWITCH : %02X\n", *(unsigned char *)0);
}
