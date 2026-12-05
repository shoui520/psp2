/*
 * RiffPromoter (vs0:vsh/common/mms/RiffPromoter.suprx): RIFF/WAVE metadata parser
 * and promoter plugin for SceMetaGen.
 */
#ifndef META_GEN_RIFF_PROMOTER_H
#define META_GEN_RIFF_PROMOTER_H

#include "../music_promoter_common.h"

namespace metagen {

class RiffPromoter : public BufferedFileReader {
public:
	RiffPromoter();
	virtual ~RiffPromoter();

	int __attribute__((noinline)) Release();
	int __attribute__((noinline)) Initialize();
	void ParseDisp(int64_t chunkSize);
	int ParseAdtl();
	int ParseInfo();
	int ParseList(uint32_t endPos);
	int ParseCue();
	void ParseFmt();
	int ParseChunks(uint64_t startOffset, uint64_t endOffset);
	int ParseRiff();
	int Parse(const char *path, MusicMetadata *outMeta);

private:
	inline int32_t ReadU16();
	inline int32_t ReadU32();
	inline int64_t ReadChunkHeader();
	inline int SeekAbs(int64_t offset);

public:
	int32_t m_flags;		/* +0x03C */
	MusicMetadata m_meta;		/* +0x040..+0x187 */
};

} /* namespace metagen */

#endif /* META_GEN_RIFF_PROMOTER_H */
