/*
 * SceNpMatching2: a lobby the title joined.
 */

#include "np_matching2_internal.h"

/* the title's lobby callbacks, one for all contexts */
SceNpMatching2LobbyEventCallback Lobby::s_eventCallback = NULL;
void *Lobby::s_eventCallbackArg = NULL;
SceNpMatching2LobbyMessageCallback Lobby::s_messageCallback = NULL;
void *Lobby::s_messageCallbackArg = NULL;

void Lobby::registerEventCallback(SceNpMatching2LobbyEventCallback cbFunc, void *cbFuncArg)
{
	s_eventCallback = cbFunc;
	s_eventCallbackArg = cbFuncArg;
}

void Lobby::registerMessageCallback(SceNpMatching2LobbyMessageCallback cbFunc, void *cbFuncArg)
{
	s_messageCallback = cbFunc;
	s_messageCallbackArg = cbFuncArg;
}
