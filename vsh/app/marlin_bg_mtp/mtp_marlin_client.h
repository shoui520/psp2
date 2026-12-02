/*
 * SceMtpMlnSvc IPMI client used by SceMarlinBgMtp (vs0:app/NPXS10029/eboot.bin) to read
 * Marlin request payloads from SceShell's MTP service and write back responses/errors.
 */
#ifndef MARLIN_BG_MTP_CLIENT_H
#define MARLIN_BG_MTP_CLIENT_H

#include <stdint.h>
#include "../../../lowlayer/src/ipmi/client.h"

class MtpMarlinClient {
public:
	MtpMarlinClient();
	~MtpMarlinClient();

	int Initialize();
	int Finalize();
	int GetInfo(uint32_t type, uint32_t size, uint32_t offset, void *buf, uint32_t *outSize);
	int SetInfo(uint32_t type, uint32_t offset, const void *buf, uint32_t size);

private:
	IPMI::Client *m_client;
};

#endif
