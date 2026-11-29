/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC008A0..0xBFC00DA0)
 * SYSTEM.CNF configuration parser: TCB, EVENT, STACK, BOOT + argument
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern int strlen();
extern int strncmp();
extern char *strcpy();
extern char *strncpy();
extern int toupper();
extern int printf();

extern char _ctype_[];

#define IS_SPACE(c)  ((_ctype_ + 1)[(unsigned char)(c)] & 0x08)
#define IS_DIGIT(c)  ((_ctype_ + 1)[(unsigned char)(c)] & 0x04)
#define IS_XDIGIT(c) ((_ctype_ + 1)[(unsigned char)(c)] & 0x44)

void parse_cnf_hex();
void parse_cnf_boot();

void
parse_system_cnf(buf, params, boot_path)
	char *buf;
	int *params;
	char *boot_path;
{
	int i;

	for (i = 0; i < 3; i++)
		params[i] = 0;
	*boot_path = 0;
	*(char *)0x180 = 0;
	parse_cnf_hex(buf, &params[0], "TCB");
	parse_cnf_hex(buf, &params[1], "EVENT");
	parse_cnf_hex(buf, &params[2], "STACK");
	parse_cnf_boot(buf, boot_path, (char *)0x180, "BOOT");
}

void
parse_cnf_hex(buf, out_val, key)
	char *buf;
	int *out_val;
	char *key;
{
	register char *p;
	register int val;
	int c;

	p = buf;
	while (*p && strncmp(p, key, strlen(key)) != 0) {
		while (*p != '\n') {
			if (*p == 0)
				return;
			p++;
		}
		p++;
	}
	p += strlen(key);
	while (IS_SPACE(*p)) {
		if (*p == '\n' || *p == 0)
			return;
		p++;
	}
	if (*p != '=')
		return;
	if (*p == '\n' || *p == 0)
		return;
	p++;
	c = *p;
	while (IS_SPACE(c)) {
		if (*p == '\n' || *p == 0)
			return;
		p++;
		c = *p;
	}
	val = 0;
	while (IS_XDIGIT(c)) {
		if (IS_DIGIT(c))
			val = (val << 4) + (c - '0');
		else
			val = (val << 4) + (toupper(*p) - 'A' + 10);
		p++;
		c = *p;
	}
	*out_val = val;
	printf("%s\t%08x\n", key, val);
}

void
parse_cnf_boot(buf, boot_path, arg_buf, key)
	char *buf;
	char *boot_path;
	char *arg_buf;
	char *key;
{
	register char *p;
	register int key_len;
	int unused_val;
	int unused_ch;
	char *val_start;
	char *end;

	p = buf;
	key_len = strlen(key);
	while (*p) {
		if (strncmp(p, key, key_len) == 0) {
			p += key_len;
			while (IS_SPACE(*p)) {
				if (*p == '\n' || *p == 0)
					return;
				p++;
			}
			if (*p != '=')
				return;
			if (*p == '\n' || *p == 0)
				return;
			p++;
			while (IS_SPACE(*p)) {
				if (*p == '\n' || *p == 0)
					return;
				p++;
			}
			val_start = p;
			while (*p != '\n')
				p++;
			*p = 0;
			end = val_start;
			while (!IS_SPACE(*(unsigned char *)end))
				end++;
			*end = 0;
			strcpy(boot_path, val_start);
			strncpy(arg_buf, end + 1, 128);
			printf("BOOT =\t%s\n", boot_path);
			printf("argument =\t%s\n", arg_buf);
			return;
		}
		while (*p != '\n') {
			if (*p == 0)
				return;
			p++;
		}
		p++;
	}
}
