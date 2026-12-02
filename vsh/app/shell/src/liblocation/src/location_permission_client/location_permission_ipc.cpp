/*
 * SceLibLocationPermission (vs0:vsh/shell/liblocation_permission.suprx):
 * IPMI client RPC wrappers talking to "SceLocationPerm" (methods 0x12340000..0x12340006).
 */
#include "vsh/lowlayer/src/ipmi/client.h"
#include "../../../livespace_db/lsdb_keys.h"

int locationPermIpcSetAppStatus(IPMI::Client *client, const char *titleId, int status)
{
	int res = 0;
	int val = status;
	IPMI::DataInfo inList[2];
	inList[0].pData = &val;
	inList[0].dataSize = sizeof(val);
	inList[1].pData = titleId;
	inList[1].dataSize = 129;

	int ret = client->invokeSyncMethod(0x12340000, inList, 2, &res, NULL, 0);
	if (ret == 0)
		ret = res;
	return ret;
}

int locationPermIpcGetMainStatus(IPMI::Client *client, int *outStatus)
{
	int res = 0;
	IPMI::BufferInfo outList[1];
	outList[0].pBuffer = outStatus;
	outList[0].bufferSize = sizeof(int);
	outList[0].outSize = 0;

	int ret = client->invokeSyncMethod(0x12340001, NULL, 0, &res, outList, 1);
	if (ret == 0)
		ret = res;
	return ret;
}

int locationPermIpcSetMainStatus(IPMI::Client *client, int status)
{
	int res = 0;
	int val = status;
	IPMI::DataInfo inList[1];
	inList[0].pData = &val;
	inList[0].dataSize = sizeof(val);

	int ret = client->invokeSyncMethod(0x12340002, inList, 1, &res, NULL, 0);
	if (ret == 0)
		ret = res;
	return ret;
}

int locationPermIpcGetParentalStatus(IPMI::Client *client, int *outStatus)
{
	int res = 0;
	IPMI::BufferInfo outList[1];
	outList[0].pBuffer = outStatus;
	outList[0].bufferSize = sizeof(int);
	outList[0].outSize = 0;

	int ret = client->invokeSyncMethod(0x12340003, NULL, 0, &res, outList, 1);
	if (ret == 0)
		ret = res;
	return ret;
}

int locationPermIpcSetParentalStatus(IPMI::Client *client, int status)
{
	int res = 0;
	int val = status;
	IPMI::DataInfo inList[1];
	inList[0].pData = &val;
	inList[0].dataSize = sizeof(val);

	int ret = client->invokeSyncMethod(0x12340004, inList, 1, &res, NULL, 0);
	if (ret == 0)
		ret = res;
	return ret;
}

int locationPermIpcGetGlobalStatus(IPMI::Client *client, int *outStatus)
{
	int res = 0;
	IPMI::BufferInfo outList[1];
	outList[0].pBuffer = outStatus;
	outList[0].bufferSize = sizeof(int);
	outList[0].outSize = 0;

	int ret = client->invokeSyncMethod(0x12340005, NULL, 0, &res, outList, 1);
	if (ret == 0)
		ret = res;
	return ret;
}

int locationPermIpcGetAppSetting(IPMI::Client *client, int *outStatus)
{
	int res = 0;
	IPMI::BufferInfo outList[1];
	outList[0].pBuffer = outStatus;
	outList[0].bufferSize = sizeof(int);
	outList[0].outSize = 0;

	int ret = client->invokeSyncMethod(0x12340006, NULL, 0, &res, outList, 1);
	if (ret == 0)
		ret = res;
	return ret;
}
