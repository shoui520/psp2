/*
 * SceTwitterDialogPlugin: SceShellSvc AppInfo / LiveSpaceDB IPC client for per-app Twitter
 * permission storage (key 0x5142318B).
 */
#ifndef TWITTER_DIALOG_TW_APPINFO_H
#define TWITTER_DIALOG_TW_APPINFO_H

#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include "../../../app/shell/src/livespace_db/lsdb_keys.h"

struct TwAppInfoEventFlag {
	SceUID evfId;
	SceUInt32 pattern;
	SceUInt32 reserved;
};

struct TwAppInfoValue {
	SceInt32 type;
	SceUInt32 pad;
	union {
		SceInt64 intVal;
		paf::string *strVal;
	} data;

	TwAppInfoValue() : type(0), pad(0)
	{
		data.intVal = 0;
	}

	~TwAppInfoValue()
	{
		Clear();
	}

	void Clear()
	{
		if (type == 1 && data.strVal != NULL) {
			delete data.strVal;
			data.strVal = NULL;
		}
		type = 0;
		data.intVal = 0;
	}
};

struct TwShellSvcIpcBuf {
	const void *data;
	SceSize size;
};

struct TwShellSvcOutBuf {
	void *data;
	SceSize size;
	SceSize outSize;
};

SceInt32 TwAppInfoSetValueImpl(const paf::string &titleId, SceUInt32 keyId,
			       const TwAppInfoValue &value, SceInt32 flag);
SceInt32 TwAppInfoSetValue(const paf::string &titleId, SceUInt32 keyId,
			   const TwAppInfoValue &value);
SceInt32 TwAppInfoGetValue(const paf::string &titleId, SceUInt32 keyId,
			   TwAppInfoValue &outValue);

SceInt32 TwAppInfoIpcGetBegin(void *client, SceInt32 *outReqId, const TwAppInfoEventFlag *evf,
			      const char *titleId, SceUInt32 keyId);
SceInt32 TwAppInfoIpcGetEnd(void *client, SceInt32 reqId, SceInt32 *outType,
			    SceInt64 *outIntVal, char *outStrBuf);
SceInt32 TwAppInfoIpcSetBegin(void *client, SceInt32 *outReqId, const TwAppInfoEventFlag *evf,
			      const char *titleId, SceUInt32 keyId, SceInt32 type,
			      SceInt64 intVal, const char *strVal);
SceInt32 TwAppInfoIpcSetEnd(void *client, SceInt32 reqId);

#endif /* TWITTER_DIALOG_TW_APPINFO_H */
