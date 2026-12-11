/*
 * The player's MP4 parser: an SceBeisobmf parser the MP4 source feeds the file's data and asks
 * for boxes by path.
 */
#include "be_isobmf.h"

BeIsobmfDecoder::BeIsobmfDecoder()
{
	m_parser = SceBeisobmf_82FDC702();
}

BeIsobmfDecoder::~BeIsobmfDecoder()
{
	SceBeisobmf_A70C1132(m_parser);
}

IsoTree *BeIsobmfDecoder::GetBoxTree()
{
	return SceBeisobmf_B66791B3(m_parser);
}

int BeIsobmfDecoder::Reset()
{
	return SceBeisobmf_D310B27E(m_parser);
}

uint64_t BeIsobmfDecoder::GetNextOffset()
{
	return SceBeisobmf_71AB7DEA(m_parser);
}

uint32_t BeIsobmfDecoder::Feed(const uint8_t *data, uint32_t size, int flags, uint64_t offset)
{
	return SceBeisobmf_D592745E(m_parser, data, size, flags, offset);
}

int BeIsobmfDecoder::Query(const char *command)
{
	return SceBeisobmf_D158B5D2(m_parser, command);
}

IsoBox *BeIsobmfDecoder::GetQueryResult()
{
	IsoBox *box;

	if (SceBeisobmf_0A70CE8D(m_parser, (void **)&box) != 0)
		return box;
	return 0;
}

bool BeIsobmfDecoder::GetBoxOffset(IsoBox *box, uint64_t *offset)
{
	if (box == 0)
		return false;
	*offset = SceBeisobmf_D643E393(box);
	return true;
}
