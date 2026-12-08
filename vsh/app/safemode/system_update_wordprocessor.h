/*
 * system_update_wordprocessor.h: SafeMode's system-update locale/region helpers,
 * battery-power check, PupWordProcessor (XML parser for EULA / new-feature text),
 * and device-format check helper.
 */
#ifndef SAFEMODE_SYSTEM_UPDATE_WORDPROCESSOR_H
#define SAFEMODE_SYSTEM_UPDATE_WORDPROCESSOR_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <bXCe/bxce_internal.h>
#include <system_update/system_update_job.h>

namespace safemode {

class WordProcessorListener {
public:
	virtual ~WordProcessorListener() {}
	virtual void onWordParsed(int kind, paf::wstring text) = 0;
};

class WordProcessor : public bXCe::Sax::DocumentHandler {
public:
	WordProcessor(WordProcessorListener *listener);
	virtual ~WordProcessor() {}

	virtual int startDocument(void *userData);
	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList);
	virtual int characters(void *userData, const char *ch, int length);
	virtual int endElement(void *userData, const char *name, int length);
	virtual int endDocument(void *userData);
	virtual int skippedText(void *userData, int type, const char *text, int length);
	virtual int entityData(void *userData, int entityType, const char *name, int length);
	virtual void fatalError(void *userData, int errorCode);

	int finalize();
	int getResult();

protected:
	bool matchesDestination(int region);

	int m_reserved[2];
	int m_lang;
	int m_dest;
	WordProcessorListener *m_listener;
	bool m_inLocale;
	bool m_inEula;
	bool m_inNewFeature;
	bool m_inStr;
	int m_strKind;
	paf::string m_text;
	bool m_localeDone;
	bool m_eulaDone;
	bool m_newFeatureDone;
	bool m_aborted;
	paf::vector<paf::string> m_destinations;
	bool m_hasDestination;
};

class PupWordProcessor : public WordProcessor {
public:
	PupWordProcessor(WordProcessorListener *listener);
	virtual ~PupWordProcessor() {}

	int initialize();
};

paf::string getLanguageCodeString(int language);
paf::string getRegionCodeString(int region);
int checkBatteryPowerInternal(int checkAdapter, bool *ok);
SystemUpdateResult checkBatteryPower(int checkAdapter, bool *ok);
int checkPupVersion(void);

} // namespace safemode

extern "C" int vshFormatCheckDevice(int mode);

#endif
