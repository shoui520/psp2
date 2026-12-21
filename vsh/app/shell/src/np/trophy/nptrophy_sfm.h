/*
 * nptrophy_sfm.h: TROPCONF.SFM / TROP_XX.SFM configuration data model,
 * XML signature header stripper, and bXCe SAX parser (0x812EBA18..0x812EDAA3).
 */
#ifndef SHELL_NP_TROPHY_SFM_H
#define SHELL_NP_TROPHY_SFM_H

#include <stdint.h>
#include <scetypes.h>
#include <bXCe/bxce_internal.h>
#include "nptrophy_runtime.h"
#include "nptrophy_io.h"

/* Parsed SFM signature from <!--Sce-Np-Trophy-Signature: ...--> */
struct TrophySfmSignature {
	uint8_t bytes[160];
	SceSize length;
};

/* Extracted title/trophy summary structs produced by TrophyConfData (0x812EC4BC, 0x812EC540) */
struct TrophyConfTitleDetails {
	TrophyCommId commId;			/* +0x00 */
	uint32_t platformMask;			/* +0x0C */
	TrophyGradeCounts gradeCounts;		/* +0x10 */
	uint32_t numGroups;			/* +0x20 */
	uint32_t reserved;			/* +0x24 */
	char titleName[128];			/* +0x28 */
	char titleDetail[1024];			/* +0xA8 */
};

struct TrophyConfTrophyDetails {
	int trophyId;				/* +0x000 */
	int grade;				/* +0x004 */
	int groupId;				/* +0x008 */
	char name[128];				/* +0x00C */
	char detail[1024];			/* +0x08C */
	int hidden;				/* +0x48C */
};

class TrophyConfData;

struct TrophyConfUintField : public TrophyHeapObject {
	uint32_t value;

	TrophyConfUintField() : value(0) {}
};

struct TrophyConfIntField : public TrophyHeapObject {
	int value;

	explicit TrophyConfIntField(int initial = 0) : value(initial) {}
};

struct TrophyConfFlagsField : public TrophyHeapObject {
	uint32_t featureFlags;
	uint32_t platformMask;

	TrophyConfFlagsField() : featureFlags(0), platformMask(0) {}
};

class TrophyConfGroup : public TrophyHeapObject {
public:
	inline __attribute__((always_inline)) TrophyConfGroup(TrophyConfData *owner, int groupId)
		: m_owner(owner), m_groupId(-2)
	{
		(void)groupId;
	}
	virtual ~TrophyConfGroup();

	int GetGroupId() const { return m_groupId.value; }
	void SetGroupId(int groupId) { m_groupId.value = groupId; }
	TrophyGrowBuffer *GetNameBuffer() { return &m_name; }
	TrophyGrowBuffer *GetDetailBuffer() { return &m_detail; }

private:
	TrophyConfData *m_owner;			/* +0x04 */
	TrophyConfIntField m_groupId;			/* +0x08 */
	TrophyGrowBuffer m_name;			/* +0x10 */
	TrophyGrowBuffer m_detail;			/* +0x28 */
};

class TrophyConfEntry : public TrophyHeapObject {
public:
	inline __attribute__((always_inline)) TrophyConfEntry(TrophyConfData *owner, int trophyId,
							      int orderIndex)
		: m_owner(owner), m_trophyId(-1), m_grade(0), m_orderIndex(orderIndex),
		  m_groupId(-2), m_hidden(0), m_platinumId(-1)
	{
		(void)trophyId;
	}
	virtual ~TrophyConfEntry();

	int SetGrade(int grade);
	int SetGroupId(int groupId);
	int SetPlatinumId(int platinumId);
	void SetHidden(bool hidden) { m_hidden.value = hidden ? 1 : 0; }
	void SetTrophyId(int trophyId) { m_trophyId.value = trophyId; }

	int GetTrophyId() const { return m_trophyId.value; }
	int GetGrade() const { return m_grade.value; }
	int GetOrderIndex() const { return m_orderIndex.value; }
	int GetGroupId() const { return m_groupId.value; }
	bool IsHidden() const { return m_hidden.value != 0; }
	int GetPlatinumId() const { return m_platinumId.value; }
	TrophyGrowBuffer *GetNameBuffer() { return &m_name; }
	TrophyGrowBuffer *GetDetailBuffer() { return &m_detail; }

private:
	TrophyConfData *m_owner;			/* +0x04 */
	TrophyConfIntField m_trophyId;			/* +0x08 */
	TrophyConfIntField m_grade;			/* +0x10 */
	TrophyConfIntField m_orderIndex;		/* +0x18 */
	TrophyGrowBuffer m_name;			/* +0x20 */
	TrophyGrowBuffer m_detail;			/* +0x38 */
	TrophyConfIntField m_groupId;			/* +0x50 */
	TrophyConfIntField m_hidden;			/* +0x58 */
	TrophyConfIntField m_platinumId;		/* +0x60 */
};

class TrophyConfData : public TrophyHeapObject {
public:
	TrophyConfData();
	virtual ~TrophyConfData();

	bool SupportsGroups() const { return (m_flags.featureFlags & 1u) != 0; }
	uint32_t GetConfVersion() const { return m_confVersion.value; }
	uint32_t GetTrophySetVersion() const { return m_trophySetVersion.value; }
	const TrophyCommId &GetCommId() const { return m_commIdField.value; }
	uint32_t GetPlatformMask() const { return m_flags.platformMask; }

	int SetConfVersion(uint32_t version);
	int SetCommId(const TrophyCommId &commId);
	int SetTrophySetVersion(uint32_t version);
	void SetPlatformMask(uint32_t mask) { m_flags.platformMask = mask; }

	int AddGroup(uint32_t groupId, TrophyConfGroup **outGroup);
	int GetGroup(uint32_t groupId, TrophyConfGroup **outGroup) const;
	int AddTrophy(uint32_t trophyId, int orderIndex, TrophyConfEntry **outEntry);
	int GetTrophy(uint32_t trophyId, TrophyConfEntry **outEntry) const;

	int Validate();
	int GetGroupBitset(uint32_t *outMask, uint32_t *outCount) const;
	int GetAllTrophyBitset(NpTrophyFlagArray *outBits, uint32_t *outCount) const;
	int GetPlatinumTargetBitset(uint32_t platinumTrophyId, NpTrophyFlagArray *outBits,
				    uint32_t *outCount) const;
	int GetHiddenTrophyBitset(NpTrophyFlagArray *outBits, uint32_t *outCount) const;
	int GetGradeTrophyBitset(int grade, NpTrophyFlagArray *outBits, uint32_t *outCount) const;
	int GetGroupTrophyBitset(int groupId, NpTrophyFlagArray *outBits, uint32_t *outCount) const;
	int CountByGrade(TrophyGradeCounts *outCounts) const;
	int CountGroupByGrade(int groupId, TrophyGradeCounts *outCounts) const;
	int BuildGradeBitsets(TrophyGradeBitsets *outBitsets) const;
	int ExportGradeMasks(NpTrophyFlagArray *outMasks) const;
	int ExtractTitleDetails(TrophyConfTitleDetails *outDetails) const;
	int ExtractTrophyDetails(uint32_t trophyId, TrophyConfTrophyDetails *outDetails) const;

	TrophyGrowBuffer *GetTitleNameBuffer() { return &m_titleName; }
	TrophyGrowBuffer *GetTitleDetailBuffer() { return &m_titleDetail; }

private:
	TrophyConfUintField m_confVersion;		/* +0x04 */
	TrophyConfCommIdField m_commIdField;		/* +0x0C */
	TrophyConfUintField m_trophySetVersion;		/* +0x1C */
	TrophyGrowBuffer m_titleName;			/* +0x28 */
	TrophyGrowBuffer m_titleDetail;			/* +0x40 */
	TrophyConfFlagsField m_flags;			/* +0x58 */
	TrophyConfEntry *m_trophies[128];		/* +0x64 */
	TrophyConfGroup *m_groups[32];			/* +0x264 */
};

/* Strips leading XML comments and extracts <!--Sce-Np-Trophy-Signature: ...--> (0x812EC5CC..0x812ECBBB) */
class TrophySfmSignatureStripper : public TrophyInputStream {
public:
	TrophySfmSignatureStripper();
	virtual ~TrophySfmSignatureStripper();

	int Init(TrophyInputStream *source);
	int Term();
	bool IsOpen() const { return m_source != 0; }
	int StripHeader(TrophyHandle *handle);
	virtual int Read(TrophyHandle *handle, void *outBuf, SceSize size, SceSize *outRead);
	int GetSignature(TrophySfmSignature *outSig, bool *outHasSig) const;
	int GetStrippedHeaderSize(SceSize *outSize) const;

private:
	int ParseSignatureHex(const char *hexText, SceSize availLen, SceSize *outConsumed);
	int ConsumeLeadingComment(const char *buf, SceSize availLen, SceSize *outConsumed,
				  int *outDone);
	int ReadAndStripHeader(TrophyHandle *handle);
	int ReadBodyChunk(TrophyHandle *handle, void *outBuf, SceSize size, SceSize *outRead);

	enum StripState {
		STRIP_STATE_HEADER	= 0,
		STRIP_STATE_BODY	= 1,
		STRIP_STATE_EOF		= 2,
		STRIP_STATE_ERROR	= 3
	};

	TrophyInputStream *m_source;
	SceSize m_headerSize;
	int m_state;
	char *m_buffer;
	SceSize m_bufferCapacity;
	SceSize m_bufferLength;
	TrophySfmSignature *m_signature;
};

/* SAX XML parser for TROPCONF.SFM / TROP_XX.SFM (0x812ECBC2..0x812EDAA3) */
class TrophySfmParser : public TrophyHeapObject, public bXCe::Sax::DocumentHandler {
public:
	TrophySfmParser();
	virtual ~TrophySfmParser();

	int Init(uint32_t parseOptions);
	int ParseChunk(const char *chunk, int length, bool isFinal);
	int ParseStream(TrophyHandle *handle, TrophyInputStream *input, TrophyHashSink *hashSink);
	int TakeConfData(const TrophyCommId *expectedCommId, TrophyConfData **outConfData);

	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList);
	virtual int characters(void *userData, const char *ch, int length);
	virtual int charactersWithOffset(void *userData, const char *ch, int length, int offset);
	virtual int endElement(void *userData, const char *name, int length);

private:
	int ParseTrophyAttributes(const bXCe::AttributeList *attrList);

	enum ParseState {
		STATE_ROOT		= 0,
		STATE_TROPHYCONF	= 1,
		STATE_NPCOMMID		= 2,
		STATE_TROPHYSET_VERSION	= 3,
		STATE_PARENTAL_LEVEL	= 4,
		STATE_TITLE_NAME	= 5,
		STATE_TITLE_DETAIL	= 6,
		STATE_TROPHY		= 7,
		STATE_TROPHY_NAME	= 8,
		STATE_TROPHY_DETAIL	= 9,
		STATE_GROUP		= 10,
		STATE_GROUP_NAME	= 11,
		STATE_GROUP_DETAIL	= 12,
		STATE_ERROR		= 13,
		STATE_DONE		= 14
	};

	bXCe::Sax::Parser m_parser;
	int m_parserInitialized;
	int m_savedSlot;
	int m_state;
	int m_lastError;
	int m_trophyOrderCounter;
	uint32_t m_parseOptions;
	TrophyConfData *m_confData;
	TrophyConfEntry *m_currentTrophy;
	TrophyConfGroup *m_currentGroup;
	TrophyGrowBuffer m_textBuffer;
};

#endif /* SHELL_NP_TROPHY_SFM_H */
