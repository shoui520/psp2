#include <kernel/processmgr.h>
#include <std/string>
#include "config.h"
#include "directory_util.h"
#include "mw_buffer.h"
#include "mw_util.h"
#include "tlv.h"
#include "user_session.h"
#include "user_storage.h"

namespace msgmw {

/* the values of the file */
enum {
	CONFIG_TAG_VERSION	= -1,
	CONFIG_TAG_FLAGS	= 1,
	CONFIG_TAG_GROUP_CHECK_DATE	= 2,
	CONFIG_TAG_OFFER_CHECK_DATE	= 3,
	CONFIG_TAG_SMAPS_CHECK_DATE	= 4
};

enum {
	CONFIG_VERSION		= 0x10000
};

Config::Config(UserSession *session) :
	m_session(session), m_flags(0), m_groupCheckDate(0), m_offerCheckDate(0), m_smapsCheckDate(0)
{
	m_mutex.Create("SceMsgMwConfig");
}

Config::~Config()
{
}

int Config::Load()
{
	ScopedLock lock(&m_mutex);
	UserStorage *storage = m_session->m_storage;
	paf::string path = storage->GetConfigPath();

	if (!FileExists(path, NULL)) {
		paf::string tempPath = storage->GetConfigTempPath();

		if (FileExists(path, NULL))
			RenameFile(tempPath, path);
	}

	TlvReader reader;
	Buffer buffer(0x8000);

	if (reader.Open(buffer.m_data, buffer.m_size, path.c_str()) == 0) {
		int version = 0;

		while (!reader.IsEnd()) {
			TlvHeader header;

			reader.ReadHeader(&header);
			switch ((SceUInt32)header.tag) {
			case CONFIG_TAG_VERSION:
				if (version != -1)
					reader.ReadValue(&version, sizeof(version));
				break;
			case CONFIG_TAG_FLAGS:
				reader.ReadValue(&m_flags, sizeof(m_flags));
				break;
			case CONFIG_TAG_GROUP_CHECK_DATE:
				reader.ReadValue(&m_groupCheckDate, sizeof(m_groupCheckDate));
				break;
			case CONFIG_TAG_OFFER_CHECK_DATE:
				reader.ReadValue(&m_offerCheckDate, sizeof(m_offerCheckDate));
				break;
			case CONFIG_TAG_SMAPS_CHECK_DATE:
				reader.ReadValue(&m_smapsCheckDate, sizeof(m_smapsCheckDate));
				break;
			default:
				version = -1;
				break;
			}
			reader.Next();
		}
		if (version == -1)
			m_flags = 0;
	}
	return 0;
}

int Config::Save()
{
	ScopedLock lock(&m_mutex);

	sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
	{
		UserStorage *storage = m_session->m_storage;
		paf::string tempPath = storage->GetConfigTempPath();

		{
			Buffer buffer(0x8000);
			TlvWriter writer(buffer.m_data, buffer.m_size, tempPath.c_str());

			writer.Add(CONFIG_TAG_FLAGS, &m_flags, sizeof(m_flags));
			writer.Add(CONFIG_TAG_GROUP_CHECK_DATE, &m_groupCheckDate, sizeof(m_groupCheckDate));
			writer.Add(CONFIG_TAG_OFFER_CHECK_DATE, &m_offerCheckDate, sizeof(m_offerCheckDate));
			writer.Add(CONFIG_TAG_SMAPS_CHECK_DATE, &m_smapsCheckDate, sizeof(m_smapsCheckDate));

			int version = CONFIG_VERSION;

			writer.Add(CONFIG_TAG_VERSION, &version, sizeof(version));
			writer.Flush();
		}

		paf::string path = storage->GetConfigPath();

		FileRemove(path);
		RenameFile(tempPath, path);
	}
	sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
	return 0;
}

void Config::GetCheckDates(SceUInt64 *groupDate, SceUInt64 *offerDate, SceUInt64 *smapsDate)
{
	*groupDate = m_groupCheckDate;
	*offerDate = m_offerCheckDate;
	*smapsDate = m_smapsCheckDate;
}

}
