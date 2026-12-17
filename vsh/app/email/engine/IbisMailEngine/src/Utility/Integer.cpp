#include "Integer.h"
#include "../IbisMailEngine/PRXMain.h"
#include <libkernel/libkernel.h>

__attribute__((noinline)) int emailIsDigit(int ch)
{
	return sceClibLookCtypeTable(ch) & 4;
}

IbisInteger::IbisInteger(int val) : value(val)
{
	m_type = IntegerType;
}

IbisInteger::~IbisInteger()
{
	value = 0;
}

bool IbisInteger::EqualsValue(const IbisInteger *other) const
{
	return other->value == value;
}

int IbisInteger::ParseInt(const char *text, int length)
{
	if (!text)
		return 0;
	if (length < 0)
		length = (int)email_strlen(text);
	int total = 0;
	int negative = 0;
	for (int i = 0; i < length; ++i) {
		if (emailIsDigit(text[i])) {
			total = total * 10 + (text[i] - '0');
		} else if (total == 0 && text[i] == '-') {
			negative = 1;
		}
	}
	return negative ? -total : total;
}

StringBase *IbisInteger::ToHexString(int val)
{
	char hex[16] = {
		'0', '1', '2', '3', '4', '5', '6', '7',
		'8', '9', 'a', 'b', 'c', 'd', 'e', 'f'
	};
	StringBase *result = new StringBase();
	while (val > 0) {
		char *digit = &hex[val & 0xf];
		val = (int)((unsigned int)val >> 4);
		result->Insert(0, digit, 1);
	}
	return result;
}

long long IbisLong::ParseLong(const char *text, int length)
{
	if (!text)
		return 0;
	if (length < 0)
		length = static_cast<int>(email_strlen(text));
	long long total = 0;
	int negative = 0;
	for (int i = 0; i < length; ++i) {
		if (emailIsDigit(text[i])) {
			total = total * 10 + (text[i] - '0');
		} else if (total == 0 && text[i] == '-') {
			negative = 1;
		}
	}
	return negative ? -total : total;
}
