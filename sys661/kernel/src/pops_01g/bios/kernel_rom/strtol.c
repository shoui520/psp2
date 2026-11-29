/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC022C0..0xBFC02B50)
 * Numeric string conversions: todigit, strtod, atof, strtoul, strtol,
 * abs, labs, atoi, atol, atob (compiled with cc2.11 -EL -O2 -G 0).
 */

extern int toupper();
extern int tolower();
extern char _ctype_[];

#define IS_ALPHA(c) ((_ctype_ + 1)[(unsigned char)(c)] & 0x03)
#define IS_DIGIT(c) ((_ctype_ + 1)[(unsigned char)(c)] & 0x04)
#define IS_SPACE(c) ((_ctype_ + 1)[(unsigned char)(c)] & 0x08)

static int
todigit(c)
	char c;
{
	int digit;

	if (IS_DIGIT(c))
		digit = c - '0';
	else if (IS_ALPHA(c))
		digit = tolower(c) - 'a' + 10;
	else
		digit = 9999999;
	return digit;
}

double
strtod(str, endptr)
	char *str;
	char **endptr;
{
	double val;
	double factor;
	int flags;
	int exp;
	int exp_val;

	val = 0.0;
	flags = 0;
	exp = 0;
	while (IS_SPACE(*str))
		str++;
	if (*str == '+') {
		str++;
	} else if (*str == '-') {
		str++;
		flags |= 1;
	}
	while (1) {
		if (IS_DIGIT(*str)) {
			val = val * 10.0 + (*str - '0');
			if (flags & 4)
				exp--;
		} else if (*str == '.') {
			flags |= 4;
		} else {
			break;
		}
		str++;
	}
	if (*str == 'e' || *str == 'E') {
		exp_val = 0;
		str++;
		if (*str == '+') {
			str++;
		} else if (*str == '-') {
			str++;
			flags |= 2;
		}
		while (IS_DIGIT(*str)) {
			if (exp_val < 1000)
				exp_val = exp_val * 10 + (*str - '0');
			str++;
		}
		if (flags & 2)
			exp -= exp_val;
		else
			exp += exp_val;
	}
	if (exp > 350)
		exp = 350;
	else if (exp < -350)
		exp = -350;
	if (endptr != 0)
		*endptr = str;
	if (val == 0.0)
		return 0.0;
	factor = 10.0;
	if (exp < 0) {
		factor = 0.1;
		exp = -exp;
	}
	while (exp-- > 0)
		val *= factor;
	return (flags & 1) ? -val : val;
}

double
atof(str)
	char *str;
{
	return strtod(str, (char **)0);
}

unsigned long
strtoul(str, endptr, base)
	char *str;
	char **endptr;
	int base;
{
	unsigned long val;
	unsigned int digit;

	val = 0;
	if (str == 0)
		return 0;
	while (IS_SPACE(*str))
		str++;
	if (base < 2 || base > 36)
		base = 0;
	if (base == 0)
		base = 10;
	if (*str == '0') {
		switch (*++str) {
		case 'x':
		case 'X':
			str++;
			base = 16;
			break;
		case 'b':
		case 'B':
			str++;
			base = 2;
			break;
		}
	} else if (toupper(*str) == 'O') {
		str++;
		base = 8;
	}
	while ((digit = todigit(*str++)) < (unsigned int)base) {
		val *= base;
		val += digit;
	}
	str--;
	*endptr = str;
	return val;
}

long
strtol(str, endptr, base)
	char *str;
	char **endptr;
	unsigned int base;
{
	long val;
	int sign;
	unsigned int digit;
	unsigned int limit;

	sign = 1;
	val = 0;
	if (str == 0)
		return 0;
	while (IS_SPACE(*str))
		str++;
	while (*str == '-') {
		str++;
		sign = -sign;
	}
	if (base < 2 || base > 36)
		base = 0;
	if (base == 0)
		base = 10;
	if (*str == '0') {
		switch (*++str) {
		case 'x':
		case 'X':
			str++;
			base = 16;
			break;
		case 'b':
		case 'B':
			str++;
			base = 2;
			break;
		}
	} else if (toupper(*str) == 'O') {
		str++;
		base = 8;
	}
	while ((digit = todigit(*str++)) < base) {
		if ((unsigned int)val > (unsigned int)-1 / base ||
		    (unsigned int)val > (unsigned int)-1)
			;
		val *= base;
		val += digit;
	}
	str--;
	*endptr = str;
	return val * sign;
}

int
abs(x)
	int x;
{
	return (x >= 0) ? x : -x;
}

long
labs(x)
	long x;
{
	return (x >= 0) ? x : -x;
}

int
atoi(str)
	char *str;
{
	unsigned int val;
	int sign;
	unsigned int base;
	unsigned int digit;
	unsigned int limit;

	sign = 1;
	base = 10;
	val = 0;
	if (str == 0)
		return 0;
	while (IS_SPACE(*str))
		str++;
	while (*str == '-') {
		str++;
		sign = -sign;
	}
	if (*str == '0') {
		switch (*++str) {
		case 'x':
		case 'X':
			str++;
			base = 16;
			break;
		case 'b':
		case 'B':
			str++;
			base = 2;
			break;
		default:
			base = 8;
			break;
		}
	}
	while ((digit = todigit(*str++)) < base) {
		if (val > (unsigned int)-1 / base || (unsigned int)-1 - val < digit)
			;
		val *= base;
		val += digit;
	}
	return val * sign;
}

long
atol(str)
	char *str;
{
	return atoi(str);
}

char *
atob(str, out_val)
	char *str;
	int *out_val;
{
	char *end;

	*out_val = strtol(str, &end, 10);
	return end;
}
