/* The request that deletes a game datum. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "web_api_requests.h"

namespace msgmw {

DeleteGameDataRequest::DeleteGameDataRequest(SceUInt64 itemId, const paf::string &onlineId)
{
	SetPath("/v1/users/%s/gameCustomData/items/%llu", onlineId.c_str(), itemId);
}

DeleteGameDataRequest::~DeleteGameDataRequest()
{
}

}
