/*
 * SceAppSettings: an application's settings store (the INI file or safe memory area that keeps
 * the values, the defaults from the application's settings XML) and the XML parser it reads that
 * file with.
 */
#ifndef APP_SETTINGS_INTERNAL_H
#define APP_SETTINGS_INTERNAL_H

#include <stddef.h>
#include <scetypes.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <vsh/app/common/src/bXCe/bxce_internal.h>
#include "app_settings_error.h"
#include "inifile_accessor.h"

typedef void *(*AppSettingsAllocFunc)(SceSize size);
typedef void *(*AppSettingsReallocFunc)(void *ptr, SceSize size);
typedef void (*AppSettingsFreeFunc)(void *ptr);

/* what AppSettings::getInstance (984AF519) takes */
struct AppSettingsInitParam {
	paf::common::SharedPtr<paf::File> xmlFile;	/* the settings XML, open */
	AppSettingsAllocFunc alloc;
	AppSettingsReallocFunc realloc;
	AppSettingsFreeFunc free;
	SceUInt32 safeMemoryOffset;
	SceSize safeMemorySize;		/* 0: the values are kept in savedata0:settings.ini */
};

/* the module's static constructors and destructors */
void appSettingsRunInitArray(void);
void appSettingsRunFiniArray(void);

/* the memory functions the application gave getInstance */
extern AppSettingsAllocFunc g_appSettingsAlloc;
extern AppSettingsReallocFunc g_appSettingsRealloc;
extern AppSettingsFreeFunc g_appSettingsFree;

inline void *AppSettingsAlloc(SceSize size)
{
	void *ptr = NULL;
	if (g_appSettingsAlloc != NULL)
		ptr = g_appSettingsAlloc(size);
	return ptr;
}

inline void AppSettingsFree(void *ptr)
{
	if (g_appSettingsFree != NULL)
		g_appSettingsFree(ptr);
}

/* the store: one instance, counted, behind the module's mutex */
class AppSettings {
public:
	AppSettings();
	~AppSettings();

	int initialize(const AppSettingsInitParam *param);
	int loadDefaults();
	inline int parseDefaults();

	/* the INI file made again: created, opened and filled with the defaults */
	inline int recreate();
	inline void terminate();

	const char *m_path;
	paf::common::SharedPtr<paf::File> m_xmlFile;
	SceInt32 m_refCount;
	bool m_initialized;
	IniFileAccessor *m_accessor;
};

/* a <... key="..." default_value="..."> element's key and default */
typedef int (*XmlDefaultValueCallback)(const char *key, const char *defaultValue, void *arg);

/* a SAX handler of the settings XML: the result of the last event that failed */
class XmlHandler : public bXCe::Sax::DocumentHandler {
public:
	XmlHandler();
	virtual ~XmlHandler() = 0;

	virtual int initialize();
	virtual int terminate();

	void setResult(int result);
	void clearResult();
	int getResult();

	int m_result;
};

/* each element's key and default value, passed to a callback */
class AppSettingsXmlHandler : public XmlHandler {
public:
	AppSettingsXmlHandler();
	virtual ~AppSettingsXmlHandler();

	virtual int startDocument(void *userData);
	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList);
	virtual int endElement(void *userData, const char *name, int length);
	virtual int endDocument(void *userData);

	void setCallback(XmlDefaultValueCallback callback, void *arg);

	XmlDefaultValueCallback m_callback;
	void *m_arg;
};

/* a settings XML read through bXCe's SAX parser, with the subclass's handler and memory */
class XmlParser {
public:
	XmlParser();
	virtual ~XmlParser();

	int initialize();
	int terminate();
	XmlHandler *getHandler();
	int parse(paf::common::SharedPtr<paf::File> file);

	virtual bXCe::Sax::Parser *createSaxParser() = 0;
	virtual void destroySaxParser(bXCe::Sax::Parser *parser) = 0;
	virtual XmlHandler *createHandler() = 0;
	virtual void destroyHandler(XmlHandler *handler) = 0;
	virtual void *allocate(SceSize size) = 0;
	virtual void deallocate(void *ptr) = 0;

	bXCe::Sax::Parser *m_saxParser;
	XmlHandler *m_handler;
	SceInt32 m_state;		/* 1 between initialize and terminate */
};

/* the defaults of an application's settings, on the application's memory */
class AppSettingsXmlParser : public XmlParser {
public:
	AppSettingsXmlParser();
	virtual ~AppSettingsXmlParser();

	int parse(paf::common::SharedPtr<paf::File> file, XmlDefaultValueCallback callback,
		  void *arg);

	virtual bXCe::Sax::Parser *createSaxParser();
	virtual void destroySaxParser(bXCe::Sax::Parser *parser);
	virtual XmlHandler *createHandler();
	virtual void destroyHandler(XmlHandler *handler);
	virtual void *allocate(SceSize size);
	virtual void deallocate(void *ptr);

	static void operator delete(void *ptr)
	{
		if (ptr != NULL)
			AppSettingsFree(ptr);
	}
};

#endif
