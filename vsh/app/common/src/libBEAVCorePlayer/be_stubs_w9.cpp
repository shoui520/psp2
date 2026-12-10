/*
 * Placeholders for functions the code at 0x81090000..0x810b0000 calls, until they are written.
 */
#include <skeleton.h>
#include "be_aac_config.h"
#include "be_isobmf.h"

STUB_FUNC(bool, BeAacConfig::Parse, (IsoBox *box))
STUB_FUNC(int, BeIsobmfDecoder::Query, (const char *command))
STUB_FUNC(IsoBox *, BeIsobmfDecoder::GetQueryResult, (void))
