/* SELF files: a program with its signature's data around it. */
#ifndef CHECKER_PUB_SELF_H
#define CHECKER_PUB_SELF_H

#include "pub_program.h"
#include "pub_temp_storage.h"

#define SELF_DIGEST_SIZE	32

/* the attributes of an application, big endian */
struct SelfAttribute {
	uint32_t version;
	uint32_t attribute;
	uint32_t physicalMemorySize;
	uint32_t appMemorySize;
	uint32_t fileMax;
	uint32_t directoryLevelMax;
	uint32_t encryptMountMax;
	uint32_t redirectMountMax;
	uint32_t reserved[56];
};

class CSelfInfo {
public:
	CSelfInfo(CStream *stream);
	virtual ~CSelfInfo();

	bool m_isValid;
	/* it was made for development: it is not encrypted */
	bool m_isFake;
	bool m_isLittle;
	uint32_t m_version;
	bool m_isNpdrm;
	/* the program authority ID is one that a game may have, or a system program's */
	bool m_isAuthorityValid;
	bool m_isAuthoritySpecial;
	bool m_isCompressed;
	bool m_hasDigest;
	uint64_t m_authorityId;
	uint64_t m_elfOffset;
	uint64_t m_headerSize;
	uint64_t m_elfSize;
	uint64_t m_versionOffset;
	uint64_t m_versionSize;
	uint8_t m_digest[SELF_DIGEST_SIZE];
	uint64_t m_controlFlags[4];
	SelfAttribute *m_attribute;
};

/*
 * Writes a compressed file into the storage as it was before. A file that is in the storage is
 * written again only when asked for. A strict one
 * must end where the program does.
 */
int UnpackSelf(CStream *stream, CTempStorage *storage, bool writesAgain, bool isStrict);
/* the libraries a program is linked with; 0 or -1 */
int GetProgramStubs(CStream *stream, CTempStorage *storage, uint32_t *sdkVersion,
		    uint32_t *requiredVersion, paf::vector<ProgramStub> *stubs);

#endif
