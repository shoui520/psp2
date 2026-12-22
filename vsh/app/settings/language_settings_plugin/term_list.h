#ifndef _LANGUAGE_SETTINGS_TERM_LIST_H_
#define _LANGUAGE_SETTINGS_TERM_LIST_H_

#include "term_dictionary.h"
#include <scetypes.h>
#include <std/vector>
#include <widget/core/widget.h>
#include <widget/w_file_list.h>
#include <widget/w_text.h>
#include <widget/w_corner_button.h>

extern const char *g_termListOkId;
extern const char *g_termListCancelId;
extern const char *g_termListSelectAllId;

struct TermListParam {
	int langId;
};

class TermOptionMenu {
public:
	typedef void (*Callback)(int itemId, void *userData);

	TermOptionMenu();
	~TermOptionMenu();

	void clearItems();
	void addItem(int itemId);
	void init(paf::ui::Widget *parent);
	void show(bool glow);
	void hide();
	void setCallback(Callback cb, void *userData)
	{
		m_callback = cb;
		m_userData = userData;
	}

private:
	void setVisible(bool visible, bool glow);
	void openPopup();
	static void onButtonPress(int eventId, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userData);
	static void onPopupClose(int result, void *userData);

	Callback m_callback;
	void *m_userData;
	paf::ui::CornerButton *m_button;
	paf::vector<int> m_items;
	int m_reserved;
};

class TermListPage : public TermDictListener {
public:
	static void Create(const TermListParam *param);
	static void Destroy();
	static TermListPage *GetInstance();

	virtual ~TermListPage();
	virtual void onDeleteComplete(int result);

	void onCreatePage(paf::ui::Widget *page);
	void updateOptionMenu();
	void hideOptionMenu();
	void reloadList();
	void openEditPage(int index);
	void updateDeleteFooter();
	void onItemChecked(int index, bool checked);
	void updateFocusNavigation(int count);
	void onListLoaded(int count, int focusIndex);
	void showLoadError(int errorCode);
	void refreshVisualizers();
	void updateModeUI();
	void disableDeleteFooter();
	void onDeleteCancel();
	void onDeleteOk();
	void onSelectAll();
	void startDeleteJob();
	void onOptionMenuSelect(int itemId);

	int getMode() const { return m_mode; }

private:
	TermListPage(const TermListParam *param)
		: m_langId(param->langId),
		  m_mode(0),
		  m_fileList(NULL),
		  m_infoText(NULL),
		  m_optionMenu(NULL),
		  m_firstLoad(false),
		  m_selectAllState(true)
	{
		TermDictManager::Create(param->langId);
		m_optionMenu = new TermOptionMenu();
		m_optionMenu->setCallback(onOptionMenuCallback, this);
	}

	static void onWidgetLayoutEvent(int eventId, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userData);
	static void onDeleteConfirmDialog(int dialogId, int result, void *userData);
	static void onWaitDialogClosed(void *userData);
	static void onOptionMenuCallback(int itemId, void *userData);
	static void onShellUtilEvent(int result, int event, int param, void *userData);

	int m_langId;
	int m_mode;
	paf::ui::FileList *m_fileList;
	paf::ui::Text *m_infoText;
	TermOptionMenu *m_optionMenu;
	bool m_firstLoad;
	bool m_selectAllState;

	static TermListPage *s_instance;
};

#endif /* _LANGUAGE_SETTINGS_TERM_LIST_H_ */
