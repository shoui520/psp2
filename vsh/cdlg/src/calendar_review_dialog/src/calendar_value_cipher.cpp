/*
 * Sony CalendarCore ValueCipher string encrypt/decrypt helpers and
 * CalendarLogDaoLocator singleton (0x810c55a4..0x810c58d0).
 */
#include <std/string.h>
#define VALUE_CIPHER_WITH_DECRYPT
#include <dbrecovery_plugin/value_cipher.h>

#include "calendar_db_types.h"
#include "calendar_nsx_types.h"

static const paf::string kLogHttpGet("GET");
#include "cal_sql_const.h"

static const char kCalendarCipherSeed[16] = "NPXS10091_00001";

CalendarLogDaoLocator *CalendarLogDaoLocator::s_instance = NULL;

bool CalEncryptString(const paf::string &plain, SceSize outBufSize, void *outBuf,
		      SceSize *outLen, int cipherKind)
{
	ValueCipher cipher(kCalendarCipherSeed, sizeof(kCalendarCipherSeed), cipherKind);
	bool ok = cipher.Decode(plain, paf::string(kCalendarCipherSeed));
	if (ok) {
		const unsigned char *data = cipher.GetData(outLen);
		if (*outLen > outBufSize) {
			ok = false;
		} else {
			sce_paf_memset(outBuf, 0, outBufSize);
			sce_paf_memcpy(outBuf, data, *outLen);
		}
	}
	return ok;
}

bool CalDecryptString(const void *encBuf, SceSize *encLen, paf::string &outPlain,
		      int cipherKind)
{
	ValueCipher cipher(kCalendarCipherSeed, sizeof(kCalendarCipherSeed), cipherKind);
	bool ok = cipher.Decrypt(encBuf, encLen, paf::string(kCalendarCipherSeed));
	if (ok) {
		SceSize len = 0;
		const unsigned char *data = cipher.GetData(&len);
		if (len != 0) {
			char buf[len + 1];
			sce_paf_memset(buf, 0, len + 1);
			sce_paf_memcpy(buf, data, len);
			outPlain = paf::string(buf);
		} else {
			ok = false;
		}
	}
	return ok;
}

CalendarLogDaoLocator::~CalendarLogDaoLocator()
{
	if (m_logSenderDao != NULL) {
		delete m_logSenderDao;
		m_logSenderDao = NULL;
	}
	if (m_logTmpDao != NULL) {
		delete m_logTmpDao;
		m_logTmpDao = NULL;
	}
}

CalendarLogDaoLocator *CalendarLogDaoLocator::Instance()
{
	if (s_instance == NULL)
		s_instance = new CalendarLogDaoLocator();
	return s_instance;
}

void CalendarLogDaoLocator::DestroyInstance()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

ILogTmpDao *CalendarLogDaoLocator::GetDao(const int32_t &kind)
{
	if (kind == 1) {
		if (m_logSenderDao == NULL)
			m_logSenderDao = new LogSenderDao();
		return m_logSenderDao;
	}
	if (kind == 2) {
		if (m_logTmpDao == NULL)
			m_logTmpDao = new LogTmpDaoImpl();
		return m_logTmpDao;
	}
	return NULL;
}
