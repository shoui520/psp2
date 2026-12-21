/*
 * tel_phone_number_util.cpp: TelPhoneNumber, TelPinCode, TelPukCode,
 * TelControlKey, TelUnblockPinInfo, and TelCarrierLockKey
 * (3.650.011-CEX: 0x813E24B4..0x813E258F, 0x813E5D3C..0x813E61DB).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/ctype.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "../tel_common.h"

namespace telephony {

/* TelPhoneNumber (0x813E24B4..0x813E258F) */
TelPhoneNumber::TelPhoneNumber()
{
	sce_paf_memset(m_digits, 0, sizeof(m_digits));
}

TelPhoneNumber::TelPhoneNumber(const char *digits)
{
	sce_paf_memset(m_digits, 0, sizeof(m_digits));
	sce_paf_strncpy(m_digits, digits, 32);
}

#ifdef TEL_RESULT_OUT_OF_LINE
/* 0x81028F48 (SceTelReg) */
TelPhoneNumber::~TelPhoneNumber()
{
}
#else
paf::common::SharedPtr<TelObject> TelPhoneNumber::Clone() const
{
	return paf::common::SharedPtr<TelObject>(new (telGetAllocator()) TelPhoneNumber(m_digits));
}
#endif

void TelPhoneNumber::SetDigits(const char *digits)
{
	sce_paf_memset(m_digits, 0, sizeof(m_digits));
	sce_paf_strncpy(m_digits, digits, 32);
}

#ifdef TEL_RESULT_OUT_OF_LINE
/* 0x81028F88 (SceTelReg) */
const char *TelPhoneNumber::GetDigits() const
{
	return m_digits;
}
#endif

/* 0x813E2520 */
bool TelPhoneNumber::IsValid() const
{
	return ValidateDigits(m_digits);
}

/* 0x813E252A */
bool TelPhoneNumber::IsEmpty() const
{
	return sce_paf_strncmp(m_digits, "", 32) == 0;
}

/* 0x813E2548 */
bool TelPhoneNumber::ValidateDigits(const char *digits)
{
	if (digits == NULL || *digits == '\0')
		return false;
	if (*digits == '+')
		++digits;
	if (digits == NULL || *digits == '\0')
		return false;
	/* the digits, and the tones a dial pad sends besides them */
	while (*digits != '\0') {
		char ch = *digits;

		if (!(ch >= '0' && ch <= '9') && !(ch >= 'a' && ch <= 'c') && ch != '#' &&
		    ch != '*')
			return false;
		++digits;
	}
	return true;
}

/* the digits' class in paf's character table */
static const int kCtypeDigit = 4;

static inline __attribute__((always_inline)) bool isAsciiDigit(char ch)
{
	return ch >= '0' && ch <= '9';
}

/* 0x813E5D3C..0x813E5E3F: TelPinCode (4..8 ASCII digits) */
TelPinCode::TelPinCode()
	: m_code("")
{
}

TelPinCode::TelPinCode(const paf::string &code)
	: m_code(code)
{
}

TelPinCode::~TelPinCode()
{
}

bool TelPinCode::IsValid() const
{
	if (m_code.length() < 4U || m_code.length() > 8U) {
		sce_paf_printf_dummy();
		return false;
	}
	for (SceSize idx = 0; idx < m_code.length(); ++idx) {
		if ((sce_paf_look_ctype_table(m_code.c_str()[idx]) & kCtypeDigit) == 0)
			return false;
	}
	return true;
}

#ifdef TEL_RESULT_OUT_OF_LINE
/* 0x8104138C (SceTelReg) */
const paf::string &TelPinCode::GetCode() const
{
	return m_code;
}
#endif

#ifdef TEL_RESULT_OUT_OF_LINE
/* 0x810413CC (SceTelReg) */
bool TelPinCode::operator!=(const TelPinCode &other) const
{
	return !(m_code == other.m_code);
}
#endif

/* 0x813E5E40..0x813E5F3B: TelPukCode (exactly 8 ASCII digits) */
TelPukCode::TelPukCode()
	: m_code("")
{
}

TelPukCode::TelPukCode(const paf::string &code)
	: m_code(code)
{
}

TelPukCode::~TelPukCode()
{
}

bool TelPukCode::IsValid() const
{
	if (m_code.length() != 8U)
		return false;
	for (SceSize idx = 0; idx < m_code.length(); ++idx) {
		if ((sce_paf_look_ctype_table(m_code.c_str()[idx]) & kCtypeDigit) == 0)
			return false;
	}
	return true;
}

#ifdef TEL_RESULT_OUT_OF_LINE
/* 0x81041498 (SceTelReg) */
const paf::string &TelPukCode::GetCode() const
{
	return m_code;
}
#endif

/* 0x813E5F3C..0x813E603B: TelControlKey (6..16 ASCII digits) */
TelControlKey::TelControlKey()
	: m_key("")
{
}

TelControlKey::TelControlKey(const paf::string &key)
	: m_key(key)
{
}

TelControlKey::~TelControlKey()
{
}

bool TelControlKey::IsValid() const
{
	SceSize len = m_key.length();
	if (len < 6U || len > 16U)
		return false;
	for (SceSize idx = 0; idx < len; ++idx) {
		if (!isAsciiDigit(m_key.c_str()[idx]))
			return false;
	}
	return true;
}

/* 0x813E603C..0x813E6113: TelUnblockPinInfo */
TelUnblockPinInfo::TelUnblockPinInfo()
{
}

TelUnblockPinInfo::TelUnblockPinInfo(const paf::string &puk, const paf::string &newPin)
	: m_puk(puk), m_newPin(newPin)
{
}

TelUnblockPinInfo::~TelUnblockPinInfo()
{
}

bool TelUnblockPinInfo::IsValid() const
{
	return m_puk.IsValid() && m_newPin.IsValid();
}

/* 0x813E6114..0x813E61DB: TelCarrierLockKey */
TelCarrierLockKey::TelCarrierLockKey()
	: TelControlKey()
{
}

TelCarrierLockKey::TelCarrierLockKey(const paf::string &key)
	: TelControlKey(key)
{
}

TelCarrierLockKey::~TelCarrierLockKey()
{
}

} /* namespace telephony */
