/*
 * SceSulpha connection listener on top of the Deci4p socket layer.
 */

#include "sulpha_internal.h"

void sulphaListenerInit(SulphaListener *listener, const SceSulphaConfig *config, SulphaServer *server)
{
	listener->server = server;
	listener->port = (SceUInt16)config->port;
	sulphaSocketInit(&listener->socket);
}

void sulphaListenerClose(SulphaListener *listener)
{
	sulphaSocketShutdown(&listener->socket);
}

SceInt32 sulphaListenerStart(SulphaListener *listener)
{
	SceInt32 res = sulphaSocketOpen(&listener->socket);
	if (res >= 0)
		return sulphaSocketBind(&listener->socket, listener->port);
	return res;
}

SceBool sulphaListenerHasPending(SulphaListener *listener)
{
	return sulphaSocketIsReadable(&listener->socket);
}

SceInt32 sulphaListenerAccept(SulphaListener *listener, SulphaSocket *outSocket)
{
	sulphaSocketAccept(&listener->socket, outSocket);
	if (sulphaSocketIsOpen(outSocket))
		return 0;
	sulphaSocketClose(outSocket);
	return SCE_SULPHA_ERROR_CONNECTION;
}
