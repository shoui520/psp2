/* The license of a PSP title: read from its EBOOT.PBP's content ID, its period checked. */
#ifndef GAME_MANUAL_PSP_LICENSE_H
#define GAME_MANUAL_PSP_LICENSE_H

#include <stdint.h>
#include <std/string>

struct PbpHeader;

class PspLicense {
public:
	PspLicense();
	virtual ~PspLicense();

	int32_t CheckPeriod(const paf::string &path);
	int32_t ReadPbpHeader(const char *path, PbpHeader *header, bool *isDiscSet);
	int32_t GetLicenseName(const paf::string &path, paf::string *name);
	int32_t Check(const paf::string &titlePath);

	int32_t m_result;
	bool m_licensed;
};

#endif
