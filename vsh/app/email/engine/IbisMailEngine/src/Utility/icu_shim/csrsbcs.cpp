#include "csrecog.h"
#include "csrsbcs.h"
#include "i18n/csrsbcs.cpp"

#if !UCONFIG_NO_CONVERSION

U_NAMESPACE_BEGIN

#include "csrsbcs_ibm.inc"

CharsetRecog_IBM424_he::~CharsetRecog_IBM424_he()
{
}

const char *CharsetRecog_IBM424_he::getLanguage() const
{
	return "he";
}

CharsetRecog_IBM424_he_rtl::~CharsetRecog_IBM424_he_rtl()
{
}

const char *CharsetRecog_IBM424_he_rtl::getName() const
{
	return "IBM424_rtl";
}

int32_t CharsetRecog_IBM424_he_rtl::match(InputText *textIn)
{
	return match_sbcs(textIn, ngrams_IBM424_he_rtl, byteMap_IBM424_he);
}

CharsetRecog_IBM424_he_ltr::~CharsetRecog_IBM424_he_ltr()
{
}

const char *CharsetRecog_IBM424_he_ltr::getName() const
{
	return "IBM424_ltr";
}

int32_t CharsetRecog_IBM424_he_ltr::match(InputText *textIn)
{
	return match_sbcs(textIn, ngrams_IBM424_he_ltr, byteMap_IBM424_he);
}

CharsetRecog_IBM420_ar::~CharsetRecog_IBM420_ar()
{
}

const char *CharsetRecog_IBM420_ar::getLanguage() const
{
	return "ar";
}

CharsetRecog_IBM420_ar_rtl::~CharsetRecog_IBM420_ar_rtl()
{
}

const char *CharsetRecog_IBM420_ar_rtl::getName() const
{
	return "IBM420_rtl";
}

int32_t CharsetRecog_IBM420_ar_rtl::match(InputText *textIn)
{
	return match_sbcs(textIn, ngrams_IBM420_ar_rtl, byteMap_IBM420_ar);
}

CharsetRecog_IBM420_ar_ltr::~CharsetRecog_IBM420_ar_ltr()
{
}

const char *CharsetRecog_IBM420_ar_ltr::getName() const
{
	return "IBM420_ltr";
}

int32_t CharsetRecog_IBM420_ar_ltr::match(InputText *textIn)
{
	return match_sbcs(textIn, ngrams_IBM420_ar_ltr, byteMap_IBM420_ar);
}

U_NAMESPACE_END

#endif
