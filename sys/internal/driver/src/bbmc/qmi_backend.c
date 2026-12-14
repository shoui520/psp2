/* QMI protocol-driver availability and channel validation. */
#include <stddef.h>
#include "bbcmd.h"
#include "qmi_backend.h"
#include <driver/bbmc.h>

/* name unknown: initialize only when the protocol driver is absent. */
int qmiInitializeBackend(void)
{
	if (qmiGetBackendControl() != NULL)
		return SCE_BBMC_ERROR_ALREADY_INITIALIZED;
	return qmiCreateBackend();
}

/* name unknown: finalize the active protocol driver. */
int qmiFinalizeBackend(void)
{
	if (qmiGetBackendControl() != NULL)
		return qmiDestroyBackend();
	return SCE_BBMC_ERROR_ALREADY_OFF;
}

/* name unknown: validate the selected transport before opening it. */
int qmiOpenTransport(unsigned int channel)
{
	if (qmiGetBackendControl() == NULL)
		return SCE_BBMC_ERROR_ALREADY_OFF;
	if (channel > 1)
		return SCE_BBMC_ERROR_INVALID_PARAM;
	return qmiConnectTransport(channel);
}

/* name unknown: validate the selected transport before closing it. */
int qmiCloseTransport(unsigned int channel)
{
	if (qmiGetBackendControl() == NULL)
		return SCE_BBMC_ERROR_ALREADY_OFF;
	if (channel > 1)
		return SCE_BBMC_ERROR_INVALID_PARAM;
	return qmiDisconnectTransport(channel);
}

/* name unknown: forward activation and its request completion callback. */
int qmiActivateChannel(unsigned int channel,
	int (*completed)(BbcmdRequest *request, int result), BbcmdRequest *request)
{
	if (qmiGetBackendControl() == NULL)
		return SCE_BBMC_ERROR_ALREADY_OFF;
	if (channel > 1)
		return SCE_BBMC_ERROR_INVALID_PARAM;
	return qmiStartProtocolChannel(channel, completed, request);
}

/* name unknown: forward deactivation and its request completion callback. */
int qmiDeactivateChannel(unsigned int channel,
	int (*completed)(BbcmdRequest *request), BbcmdRequest *request)
{
	if (qmiGetBackendControl() == NULL)
		return SCE_BBMC_ERROR_ALREADY_OFF;
	if (channel > 1)
		return SCE_BBMC_ERROR_INVALID_PARAM;
	return qmiStopProtocolChannel(channel, completed, request);
}

/* name unknown: preserve both words forwarded to the driver callback. */
int qmiSuspendChannel(unsigned int channel,
	void *forwardedValue1, void *forwardedValue2)
{
	if (qmiGetBackendControl() == NULL)
		return SCE_BBMC_ERROR_ALREADY_OFF;
	if (channel > 1)
		return SCE_BBMC_ERROR_INVALID_PARAM;
	return qmiPauseProtocolChannel(channel, forwardedValue1, forwardedValue2);
}

/* name unknown: preserve both words forwarded to the driver callback. */
int qmiResumeChannel(unsigned int channel,
	void *forwardedValue1, void *forwardedValue2)
{
	if (qmiGetBackendControl() == NULL)
		return SCE_BBMC_ERROR_ALREADY_OFF;
	if (channel > 1)
		return SCE_BBMC_ERROR_INVALID_PARAM;
	return qmiResumeProtocolChannel(channel, forwardedValue1, forwardedValue2);
}

/* name unknown: acquire an instance for a non-null client record. */
int qmiAcquireClientInstance(BbcmdProtocolClient *client)
{
	if (qmiGetBackendControl() == NULL)
		return SCE_BBMC_ERROR_ALREADY_OFF;
	if (client != NULL)
		return qmiGetClientInstance_internal(client);
	return SCE_BBMC_ERROR_INVALID_PARAM;
}

/* name unknown: release the selected non-null client instance. */
int qmiReleaseClientInstance(BbcmdProtocolClient *client)
{
	if (qmiGetBackendControl() == NULL)
		return SCE_BBMC_ERROR_ALREADY_OFF;
	if (client != NULL)
		return qmiReleaseClientInstanceInternal(client);
	return SCE_BBMC_ERROR_INVALID_PARAM;
}

/* name unknown: reset the clients belonging to an active protocol driver. */
int qmiResetClientInstances(void)
{
	if (qmiGetBackendControl() != NULL)
		return qmiResetClientInstancesInternal();
	return SCE_BBMC_ERROR_ALREADY_OFF;
}

/* name unknown: forward a non-null client request to its active instance. */
int qmiSendClientRequest(BbcmdProtocolClient *client)
{
	if (qmiGetBackendControl() == NULL)
		return SCE_BBMC_ERROR_ALREADY_OFF;
	if (client != NULL)
		return qmiSendClientRequestInternal(client);
	return SCE_BBMC_ERROR_INVALID_PARAM;
}
