/*
 * nptrophy_signed_sfm.cpp: TrophySignedSfmParser and TrophySignedSfmReader
 * (0x812D726C..0x812D73E5, 0x812D7B18..0x812D7CE5).
 */
#include "nptrophy_storage.h"
#include "nptrophy_net.h"

extern "C" void *sceNpCommonMallocNpServerName(SceSize size);
extern "C" void sceNpCommonFreeNpServerName(void *ptr);

TrophySignedSfmParser::TrophySignedSfmParser()
	: m_verifier(NULL),
	  m_signatureCopy(NULL)
{
}

TrophySignedSfmParser::~TrophySignedSfmParser()
{
	if (m_verifier != NULL)
		delete m_verifier;
	if (m_signatureCopy != NULL)
		sceNpCommonFreeNpServerName(m_signatureCopy);
}

int TrophySignedSfmParser::InitSigned(uint32_t parseOptions)
{
	int ret = Init(parseOptions);
	return (ret >= 0) ? 0 : ret;
}

int TrophySignedSfmParser::ParseSignedStream(TrophyHandle *handle,
					     TrophySfmSignatureStripper *stripper)
{
	TrophySfmSignature sig;
	bool hasSig;
	int ret = stripper->StripHeader(handle);
	if (ret >= 0) {
		ret = stripper->GetSignature(&sig, &hasSig);
		if (ret >= 0) {
			if (hasSig) {
				m_signatureCopy = (TrophySfmSignature *)
					sceNpCommonMallocNpServerName(sizeof(TrophySfmSignature));
				if (m_signatureCopy == NULL) {
					ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
				} else {
					sceClibMemcpy_safe(m_signatureCopy, &sig,
							   sizeof(TrophySfmSignature));
					m_verifier = new TrophySfmSignatureVerifier();
					if (m_verifier == NULL) {
						ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
					} else {
						ret = m_verifier->Init(m_signatureCopy);
					}
				}
			}
			if (ret >= 0) {
				ret = ParseStream(handle, stripper, m_verifier);
				if (ret >= 0) {
					bool requireOfficial = false;
					ret = npTrophyRequireSfmSignature(&requireOfficial);
					if (ret >= 0) {
						if (requireOfficial) {
							if (m_verifier == NULL) {
								ret = NP_TROPHY_ERR_SIG_VERIFY_FAILED;
							} else {
								ret = m_verifier->Verify(
									m_signatureCopy);
								if (ret >= 0)
									ret = 0;
							}
						} else {
							ret = 0;
						}
					}
				}
			}
		}
	}

	if (m_signatureCopy != NULL) {
		sceNpCommonFreeNpServerName(m_signatureCopy);
		m_signatureCopy = NULL;
	}
	if (m_verifier != NULL) {
		delete m_verifier;
		m_verifier = NULL;
	}
	return ret;
}

int TrophySignedSfmParser::TakeSignedConfData(const TrophyCommId *expectedCommId,
					      TrophyConfData **outConfData)
{
	return TakeConfData(expectedCommId, outConfData);
}

TrophySignedSfmReader::TrophySignedSfmReader()
{
}

TrophySignedSfmReader::~TrophySignedSfmReader()
{
}

int TrophySignedSfmReader::Init(uint32_t parseOptions)
{
	int ret = m_parser.InitSigned(parseOptions);
	return (ret >= 0) ? 0 : ret;
}

int TrophySignedSfmReader::Parse(TrophyHandle *handle, TrophyInputStream *input)
{
	int ret = m_stripper.Init(input);
	if (ret >= 0) {
		ret = m_parser.ParseSignedStream(handle, &m_stripper);
		if (ret >= 0)
			return 0;
	}
	if (m_stripper.IsOpen())
		m_stripper.Term();
	return ret;
}

int TrophySignedSfmReader::TakeConfHandle(const TrophyCommId *expectedCommId, int lang,
					  TrophyConfHandle **outHandle)
{
	TrophyConfData *confData = NULL;
	int ret = m_parser.TakeSignedConfData(expectedCommId, &confData);
	SceSize headerSize;
	if (ret < 0 || (ret = m_stripper.GetStrippedHeaderSize(&headerSize)) < 0) {
		if (confData != NULL)
			delete confData;
		return ret;
	}

	TrophyConfHandle *confHandle = new TrophyConfHandle();
	if (confHandle == NULL) {
		if (confData != NULL)
			delete confData;
		return NP_TROPHY_ERR_OUT_OF_MEMORY;
	}

	confHandle->Assign(&confData, headerSize, lang);
	*outHandle = confHandle;
	return 0;
}

int TrophySignedSfmReader::TakeConfData(const TrophyCommId *expectedCommId,
					TrophyConfData **outConfData)
{
	return m_parser.TakeSignedConfData(expectedCommId, outConfData);
}

TrophySignedSfmStream::TrophySignedSfmStream()
	: m_teeStream(), m_stripper(), m_parser()
{
}

TrophySignedSfmStream::~TrophySignedSfmStream()
{
}

int TrophySignedSfmStream::Init(uint32_t parseOptions, TrophyInputStream *input,
				TrophyOutputStream *output, TrophyHashSink *hashSink)
{
	m_teeStream.Init(input, output, hashSink);
	int ret = m_stripper.Init(&m_teeStream);
	if (ret < 0)
		return ret;
	ret = m_parser.InitSigned(parseOptions);
	if (ret < 0)
		return ret;
	return 0;
}

int TrophySignedSfmStream::Parse(TrophyHandle *handle)
{
	int ret = m_parser.ParseSignedStream(handle, &m_stripper);
	return (ret >= 0) ? 0 : ret;
}

int TrophySignedSfmStream::TakeConfHandle(const TrophyCommId *expectedCommId, int lang,
					  TrophyConfHandle **outHandle)
{
	TrophyConfData *confData = NULL;
	int ret = m_parser.TakeSignedConfData(expectedCommId, &confData);
	if (ret < 0) {
		if (confData != NULL)
			delete confData;
		return ret;
	}
	SceSize headerSize = 0;
	ret = m_stripper.GetStrippedHeaderSize(&headerSize);
	if (ret < 0) {
		if (confData != NULL)
			delete confData;
		return ret;
	}
	TrophyConfHandle *confHandle = new TrophyConfHandle();
	if (confHandle == NULL) {
		if (confData != NULL)
			delete confData;
		return NP_TROPHY_ERR_OUT_OF_MEMORY;
	}
	confHandle->Assign(&confData, headerSize, lang);
	*outHandle = confHandle;
	return 0;
}
