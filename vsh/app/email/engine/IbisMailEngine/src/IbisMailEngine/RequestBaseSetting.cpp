#include "RequestBaseSetting.h"
#include "../Data/BaseSetting.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Integer.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestBaseSetting.cpp")

RequestBaseSetting::RequestBaseSetting(int sequenceId)
	: EventRequest(sequenceId, 1001, 1001)
{
	m_autoFetchInterval = 0;
	m_bccMe = 0;
	m_viewOrder = 0;
	m_unreadCountDisplay = 0;
}

void RequestBaseSetting::ClearParameter()
{
}

RequestBaseSetting::~RequestBaseSetting()
{
}

int RequestBaseSetting::GetBaseSetting(SqliteDatabase *db, EmailBaseSetting *setting)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectBaseSetting());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":SettingID", 1);
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	ret = 0;
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> autoFetchInterval(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> bccMe(rs->GetInt(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> viewOrder(rs->GetInt(2, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> unreadCountDisplay(rs->GetInt(3, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		setting->autoFetchInterval = autoFetchInterval->value;
		setting->bccMe = bccMe->value;
		setting->viewOrder = viewOrder->value;
		setting->unreadCountDisplay = unreadCountDisplay->value;
	} else {
		ret = 0x80106A94;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestBaseSetting::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 67);
		return false;
	}
	EmailBaseSetting *setting = new EmailBaseSetting();
	int ret = GetBaseSetting(db.operator->(), setting);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
					  REQUEST_SOURCE, 76);
		delete setting;
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), setting);
	else
		delete setting;
	return true;
}

bool RequestBaseSetting::CheckParameter(EventListener *listener)
{
	return false;
}
