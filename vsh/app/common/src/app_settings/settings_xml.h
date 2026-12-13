/*
 * The settings UI XML: a <system_settings> or <application_settings> document whose
 * <setting_list>s hold the elements the settings pages show.  No Sony name for these classes
 * survives (names ours).
 */
#ifndef APP_SETTINGS_SETTINGS_XML_H
#define APP_SETTINGS_SETTINGS_XML_H

#include <stddef.h>
#include <std/string>
#include <std/vector>
#include "app_settings_internal.h"
#include "element_types.h"

/* what SettingsXmlParser::getSettingsType tells */
enum SettingsXmlType {
	SETTINGS_XML_TYPE_UNKNOWN = -1,
	SETTINGS_XML_TYPE_SYSTEM = 0,		/* <system_settings plugin="..."> */
	SETTINGS_XML_TYPE_APPLICATION = 1	/* <application_settings bg_color="..." ...> */
};

/* where SettingsXmlHandler is in the document */
enum SettingsXmlState {
	SETTINGS_XML_STATE_SEARCH = 0,		/* before the setting_list asked for */
	SETTINGS_XML_STATE_LIST = 1,		/* in it: its elements are made */
	SETTINGS_XML_STATE_NESTED_LIST = 2,	/* in a setting_list inside it */
	SETTINGS_XML_STATE_DONE = 3
};

/* the elements of one setting_list (the first, or the one with the id asked for) made, and the
   root element's attributes kept */
class SettingsXmlHandler : public XmlHandler {
public:
	SettingsXmlHandler();
	virtual ~SettingsXmlHandler();

	virtual int startDocument(void *userData);
	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList);
	virtual int endElement(void *userData, const char *name, int length);
	virtual int endDocument(void *userData);
	/* the elements made so far deleted */
	virtual void fatalError(void *userData, int errCode);
	virtual int initialize();
	virtual int terminate();

	/* where the setting_list's elements go; the ids registered so far forgotten */
	int setElementList(ElementList *elements);
	/* the id of the setting_list to read; none: the first */
	int setListId(const char *id);

	paf::string getRootName();
	paf::string getPlugin();
	paf::string getBgColor();
	paf::string getBgTexture();
	paf::string getHeaderFooterTextColor();
	paf::string getTitleTextColor();
	paf::string getValueTextColor();
#ifdef SYSTEM_SETTINGS_CORE
	paf::string getBackButtonColor();
#endif

	/* an element started: made in the list, its id registered outside it */
	int startItem(void *userData, const char *name, int length,
		      const bXCe::AttributeList *attrList);
	/* the current element checked and given to its parent (or the list) */
	int endItem();
	int startSettingList(void *userData, const char *name, int length,
			     const bXCe::AttributeList *attrList);
	int startApplicationSettings(void *userData, const char *name, int length,
				     const bXCe::AttributeList *attrList);
	int startSystemSettings(void *userData, const char *name, int length,
				const bXCe::AttributeList *attrList);

	ElementFactory *m_factory;
	paf::string m_rootName;
	paf::string m_plugin;
	paf::string m_bgColor;
	paf::string m_bgTexture;
	paf::string m_headerFooterTextColor;
	paf::string m_titleTextColor;
	paf::string m_valueTextColor;
	paf::string m_backButtonColor;
	ElementList *m_elements;
	ElementList m_openElements;	/* the elements started and not ended, outermost first */
	paf::string m_listId;
	SceInt32 m_state;		/* SettingsXmlState */
	SceInt32 m_depth;		/* of the current element; the root is 1 */
	SceInt32 m_listDepth;		/* of the list's own elements */
	SceInt32 m_nestedListDepth;	/* of the nested setting_list */
};

/* the settings UI XML read on paf's heap */
class SettingsXmlParser : public XmlParser {
public:
	SettingsXmlParser();
	virtual ~SettingsXmlParser();

	/* the first setting_list's elements */
	int parse(paf::common::SharedPtr<paf::File> file, ElementList *elements);
	/* the elements of the setting_list with this id */
	int parse(paf::common::SharedPtr<paf::File> file, const char *listId,
		  ElementList *elements);

	/* SettingsXmlType of the document read */
	int getSettingsType();
	paf::string getPlugin();
	paf::string getBgColor();
	paf::string getBgTexture();
	paf::string getHeaderFooterTextColor();
	paf::string getTitleTextColor();
	paf::string getValueTextColor();
#ifdef SYSTEM_SETTINGS_CORE
	paf::string getBackButtonColor();
#endif

	virtual bXCe::Sax::Parser *createSaxParser();
	virtual void destroySaxParser(bXCe::Sax::Parser *parser);
	virtual XmlHandler *createHandler();
	virtual void destroyHandler(XmlHandler *handler);
	virtual void *allocate(SceSize size);
	virtual void deallocate(void *ptr);
};

#endif
