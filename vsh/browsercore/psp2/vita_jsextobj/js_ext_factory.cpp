#include <string.h>
#include "vita_jsextobj_internal.h"

namespace SceWebCore {

namespace {

const char *FindWildcardSuffix(const char *pattern, int32_t patternLen, int32_t *outSuffixLen)
{
	if (pattern == NULL || patternLen <= 0) {
		*outSuffixLen = 0;
		return NULL;
	}
	for (int32_t i = 0; i < patternLen; ++i) {
		if (pattern[i] == '*' && pattern[i + 1] == '.') {
			*outSuffixLen = patternLen - 2;
			return pattern + i + 2;
		}
	}
	*outSuffixLen = 0;
	return NULL;
}

bool MatchSuffixReverse(const char *str, int32_t strLen, const char *suffix, int32_t suffixLen)
{
	if (str == NULL || suffix == NULL || strLen == 0 || suffixLen == 0)
		return false;
	int32_t i = suffixLen - 1;
	const char *sPtr = str + strLen - 1;
	const char *pPtr = suffix + i;
	while (i >= 0) {
		if (*sPtr != *pPtr)
			return false;
		--i;
		--sPtr;
		--pPtr;
	}
	return true;
}

static bool MatchUrlHostWithPattern(ICEUrl *url, const char *pattern, int32_t patternLen)
{
	CERefPtr<ICEUrl> urlRef(url);
	const uint16_t *hostUtf16 = NULL;
	size_t hostLen = 0;

	if (!urlRef)
		return false;
	if (urlRef->GetHost(&hostUtf16, &hostLen) != CE_S_OK)
		return false;

	char *hostAscii = new char[hostLen + 1];
	if (hostAscii == NULL)
		return false;

	ConvertUtf16ToUtf8(hostAscii, hostLen + 1, hostUtf16);

	bool matched = false;
	int32_t suffixLen = 0;
	const char *wildcardSuffix = FindWildcardSuffix(pattern, patternLen, &suffixLen);
	if (wildcardSuffix != NULL) {
		matched = MatchSuffixReverse(hostAscii, static_cast<int32_t>(hostLen),
		                             wildcardSuffix, suffixLen);
	} else {
		if (hostLen == static_cast<size_t>(patternLen) &&
		    strncmp(hostAscii, pattern, hostLen) == 0) {
			matched = true;
		}
	}

	delete hostAscii;
	return matched;
}

} /* namespace */

VitaJSExtObjectFactory::VitaJSExtObjectFactory(const char *name,
                                               CreateObjectFunc createFn,
                                               uint32_t flags)
	: m_flags(flags), m_createFunc(createFn), m_certMap(), m_instanceCount(0)
{
	strncpy(m_name, name, sizeof(m_name));
	m_name[sizeof(m_name) - 1] = '\0';
}

VitaJSExtObjectFactory::~VitaJSExtObjectFactory()
{
}

VitaJSExtObject *VitaJSExtObjectFactory::CreateObject(void)
{
	VitaJSExtObject *obj = m_createFunc();
	if (obj != NULL)
		++m_instanceCount;
	return obj;
}

void VitaJSExtObjectFactory::DestroyObject(VitaJSExtObject *obj)
{
	if (m_instanceCount == 0 || obj == NULL)
		return;

	delete obj;
	--m_instanceCount;
	if (m_instanceCount == 0) {
		for (std::map<std::string, VitaCertInfo *>::iterator it = m_certMap.begin();
		     it != m_certMap.end(); ++it) {
			if (it->second != NULL)
				delete it->second;
		}
		m_certMap.clear();
	}
}

int32_t VitaJSExtObjectFactory::VerifyAndRegisterCert(ICEUrl *url, VitaCertInfo *cert)
{
	if (cert != NULL) {
		for (int32_t i = 0; i < GetAllowedHostCount(); ++i) {
			const char *allowedHost = GetAllowedHost(i);
			std::multimap<std::string, std::string> attrs = cert->subjects[0]->attributes;
			std::multimap<std::string, std::string>::iterator cnIt = attrs.find("commonName");
			const char *cnStr = cnIt->second.c_str();
			int32_t cnLen = static_cast<int32_t>(cnIt->second.length());

			if (allowedHost != NULL) {
				int32_t suffixLen = 0;
				const char *wildcardSuffix = FindWildcardSuffix(allowedHost, cnLen, &suffixLen);
				if (cnStr != NULL && MatchUrlHostWithPattern(url, cnStr, cnLen)) {
					if (strncmp(cnStr, allowedHost, static_cast<size_t>(cnLen)) == 0 ||
					    MatchSuffixReverse(cnStr, cnLen, wildcardSuffix, suffixLen)) {
						if (m_certMap.find(allowedHost) == m_certMap.end()) {
							m_certMap[allowedHost] = cert;
							cert->cachedByFactory = true;
							break;
						}
					}
				}
			}
		}
	}
	return IsUrlAllowed(url);
}

VitaCertInfo *VitaJSExtObjectFactory::FindCertByUrl(ICEUrl *url)
{
	if (m_certMap.empty())
		return NULL;

	for (std::map<std::string, VitaCertInfo *>::iterator it = m_certMap.begin();
	     it != m_certMap.end(); ++it) {
		VitaCertInfo *cert = it->second;
		std::multimap<std::string, std::string> attrs = cert->subjects[0]->attributes;
		std::multimap<std::string, std::string>::iterator cnIt = attrs.find("commonName");
		const char *cnStr = cnIt->second.c_str();
		int32_t cnLen = static_cast<int32_t>(cnIt->second.length());

		if (cnStr != NULL && MatchUrlHostWithPattern(url, cnStr, cnLen))
			return cert;
	}
	return NULL;
}

char *VitaJSExtObjectFactory::ExtractUrlHost(ICEUrl *url, size_t *outLen)
{
	CERefPtr<ICEUrl> urlRef(url);
	const uint16_t *hostUtf16 = NULL;
	size_t hostLen = 0;

	if (!urlRef)
		return NULL;
	if (urlRef->GetHost(&hostUtf16, &hostLen) != CE_S_OK)
		return NULL;

	char *hostAscii = new char[hostLen + 1];
	if (hostAscii == NULL)
		return NULL;

	if (ConvertUtf16ToUtf8(hostAscii, hostLen + 1, hostUtf16) == 0) {
		delete hostAscii;
		return NULL;
	}

	if (outLen != NULL)
		*outLen = hostLen;
	return hostAscii;
}

int32_t VitaJSExtObjectFactory::CheckUrlHost(ICEUrl *url, const char *pattern)
{
	if (m_certMap.empty())
		return 0;

	for (std::map<std::string, VitaCertInfo *>::iterator it = m_certMap.begin();
	     it != m_certMap.end(); ++it) {
		VitaCertInfo *cert = it->second;
		std::multimap<std::string, std::string> attrs = cert->subjects[0]->attributes;
		std::multimap<std::string, std::string>::iterator cnIt = attrs.find("commonName");
		const char *cnStr = cnIt->second.c_str();
		int32_t cnLen = static_cast<int32_t>(cnIt->second.length());

		for (int32_t k = 0; k < GetAllowedHostCount(); ++k) {
			const char *target = (pattern != NULL) ? pattern : GetAllowedHost(k);
			if (target != NULL) {
				int32_t suffixLen = 0;
				const char *wildcardSuffix = FindWildcardSuffix(target, cnLen, &suffixLen);
				if (cnStr != NULL && MatchUrlHostWithPattern(url, cnStr, cnLen)) {
					if (strncmp(cnStr, target, static_cast<size_t>(cnLen)) == 0 ||
					    MatchSuffixReverse(cnStr, cnLen, wildcardSuffix, suffixLen)) {
						return 1;
					}
				}
			}
		}
	}
	return 0;
}

int32_t VitaJSExtObjectFactory::CheckCertAttribute(ICEUrl *url,
                                                   const char *attrName,
                                                   const char *attrValue)
{
	size_t hostLen = 0;
	char *hostAscii = ExtractUrlHost(url, &hostLen);
	if (hostAscii == NULL)
		return 0;

	std::string hostKey;
	hostKey.assign(hostAscii, hostLen);

	std::map<std::string, VitaCertInfo *>::iterator mapIt = m_certMap.find(hostKey);
	if (mapIt == m_certMap.end()) {
		delete hostAscii;
		return 0;
	}
	delete hostAscii;

	VitaCertInfo *cert = mapIt->second;
	std::multimap<std::string, std::string> attrs = cert->subjects[0]->attributes;
	typedef std::multimap<std::string, std::string>::iterator AttrIter;
	std::pair<AttrIter, AttrIter> range = attrs.equal_range(attrName);

	for (AttrIter it = range.first; it != range.second; ++it) {
		const char *valStr = it->second.c_str();
		size_t valLen = it->second.length();
		if (strncmp(valStr, attrValue, valLen) == 0 && attrValue[valLen] == '\0')
			return 1;
	}
	return 0;
}

} /* namespace SceWebCore */
