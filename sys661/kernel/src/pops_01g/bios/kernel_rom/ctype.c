/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC02EA0..0xBFC02F20)
 * Character case conversion: toupper, tolower (compiled with cc2.11 -EL -O2 -G 0).
 */

extern char g_ctypeTable[];

char
toupper(ch)
	char ch;
{
	if ((g_ctypeTable + 1)[ch & 0xff] & 0x02)
		ch = (ch & 0xff) - 0x20;
	return ch;
}

char
tolower(ch)
	char ch;
{
	if ((g_ctypeTable + 1)[ch & 0xff] & 0x01)
		ch = (ch & 0xff) + 0x20;
	return ch;
}
