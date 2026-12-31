/*
 * Shared EulaUrlBuilder declaration for signin_ext and the signup scenes.
 * The implementation lives in signin_ext_eula.cpp.
 */
#ifndef SYS_USERMODE_SIGNIN_EXT_EULA_URL_BUILDER_H
#define SYS_USERMODE_SIGNIN_EXT_EULA_URL_BUILDER_H

#include <stdint.h>
#include <std/string>

class EulaUrlBuilder {
public:
	EulaUrlBuilder();
	virtual ~EulaUrlBuilder() {}

	void SetVersioned(int32_t versioned);
	void SetDocType(int32_t docType);
	void SetCountry(const char *country);
	void SetLanguage(const char *language);
	void SetPageIndex(int32_t pageIndex);
	const char *GetUrl(void);

	int32_t m_versioned;
	int32_t m_docType;
	const char *m_country;
	const char *m_language;
	int32_t m_pageIndex;
	paf::string m_url;
	bool m_dirty;
};

typedef EulaUrlBuilder SignupEulaUrlBuilder;

#endif
