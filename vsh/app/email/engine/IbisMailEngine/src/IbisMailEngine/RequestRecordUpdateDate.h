#pragma once

#include "EventRequest.h"
#include <scetypes.h>
#include <stddef.h>

class SqliteDatabase;
class StringBase;

class RequestRecordUpdateDate : public EventRequest {
public:
	explicit RequestRecordUpdateDate(int sequenceId);
	virtual ~RequestRecordUpdateDate();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	void SetUpdateDate(const SceDateTime *value)
	{
		if (m_updateDate) {
			delete m_updateDate;
			m_updateDate = NULL;
		}
		m_updateDate = new SceDateTime(*value);
	}

	SceDateTime *m_updateDate;
	int m_accountId;
	int m_folderId;

private:
	int UpdateSettingUpdateDate(SqliteDatabase *db, StringBase *updateDate);
	int UpdateAccountUpdateDate(SqliteDatabase *db, StringBase *updateDate);
	int UpdateFolderUpdateDate(SqliteDatabase *db, StringBase *updateDate);
};
