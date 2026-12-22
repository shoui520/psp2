#ifndef _LANGUAGE_SETTINGS_TERM_EDIT_H_
#define _LANGUAGE_SETTINGS_TERM_EDIT_H_

#include "term_dictionary.h"
#include <scetypes.h>
#include <std/string>
#include <widget/core/widget.h>
#include <widget/w_text_box.h>
#include <widget/w_scroll_view_base.h>

extern const char *g_termEditOkId;
extern const char *g_termEditCancelId;

struct TermEditParam {
	int isJapanese;
	int langId;
	int editIndex;
};

class TermTextBoxListener {
public:
	virtual ~TermTextBoxListener() {}
	virtual void onBeginEdit(const char *name) { (void)name; }
	virtual void onEndEdit(const char *name) { (void)name; }
	virtual void onEnterKey(const char *name) { (void)name; }
	virtual void onLayout(const char *name) { (void)name; }
};

class TermTextBox {
public:
	TermTextBox(paf::ui::TextBox *textBox, TermTextBoxListener *listener)
		: m_textBox(textBox),
		  m_reserved(0),
		  m_listener(listener)
	{
	}

	void setup(const char *name, const paf::wstring &guideText,
		   int langId, int bgStyle, int maxLen);
	void onEvent(int eventId);
	static void eventCallback(int eventId, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userData);

	paf::ui::TextBox *getWidget() const { return m_textBox; }

private:
	paf::ui::TextBox *m_textBox;
	int m_reserved;
	TermTextBoxListener *m_listener;
};

class TermEditBase : public TermDictListener {
public:
	static void Create(const TermEditParam *param);
	static void Destroy();
	static TermEditBase *GetInstance();

	virtual ~TermEditBase() {}
	virtual void onAddComplete(int result) { onSaveComplete(result); }
	virtual void onModifyComplete(int result) { onSaveComplete(result); }
	virtual void onCreatePage(paf::ui::Widget *page) { (void)page; }
	virtual void updateFooterButtons() {}
	virtual void onOk() {}
	virtual void onCancel();

	void showSaveError(int errorCode);
	void onSaveComplete(int result);

protected:
	TermEditBase(const TermEditParam *param)
		: m_isJapanese(param->isJapanese),
		  m_langId(param->langId),
		  m_editIndex(param->editIndex),
		  m_reserved(0)
	{
	}

	int m_isJapanese;
	int m_langId;
	int m_editIndex;
	int m_reserved;

	static TermEditBase *s_instance;
};

class TermEditGeneral : public TermEditBase, public TermTextBoxListener {
public:
	explicit TermEditGeneral(const TermEditParam *param);
	virtual ~TermEditGeneral();

	virtual void onCreatePage(paf::ui::Widget *page);
	virtual void updateFooterButtons();
	virtual void onOk();

	virtual void onBeginEdit(const char *name) { (void)name; }
	virtual void onEndEdit(const char *name);
	virtual void onEnterKey(const char *name);

private:
	TermTextBox *m_tangoBox;
};

class TermEditJapanese : public TermEditBase, public TermTextBoxListener {
public:
	explicit TermEditJapanese(const TermEditParam *param);
	virtual ~TermEditJapanese();

	virtual void onCreatePage(paf::ui::Widget *page);
	virtual void updateFooterButtons();
	virtual void onOk();

	virtual void onBeginEdit(const char *name);
	virtual void onEndEdit(const char *name);
	virtual void onEnterKey(const char *name);
	virtual void onLayout(const char *name);

private:
	void scrollToTango(bool focused);
	void updateTangoPosition();

	TermTextBox *m_yomiBox;
	TermTextBox *m_tangoBox;
	paf::ui::ScrollView *m_scrollView;
};

#endif /* _LANGUAGE_SETTINGS_TERM_EDIT_H_ */
