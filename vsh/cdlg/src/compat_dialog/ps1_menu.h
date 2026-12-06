/*
 * SceCompatDialogPlugin (vs0:sys/external/libcdlg_compat.suprx):
 * PS1 emulator menu, controller/touch/custom button settings, disc switch,
 * reset game, screenshot capture, and custom screen mode editor
 * (0x810037DC..0x8101EB94).
 */
#ifndef PS1_MENU_H
#define PS1_MENU_H

#include <scetypes.h>
#include <std/string>
#include <widget/w_list_view.h>

class CompatMenuRoot;
struct PageHistoryEntry;

class Ps1TopMenuItemFactory : public paf::ui::listview::ItemFactory {
public:
	Ps1TopMenuItemFactory() {}
	virtual ~Ps1TopMenuItemFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param);
};

class Ps1ControllerSettingsItemFactory : public paf::ui::listview::ItemFactory {
public:
	Ps1ControllerSettingsItemFactory() {}
	virtual ~Ps1ControllerSettingsItemFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param);
};

class Ps1OtherSettingsItemFactory : public paf::ui::listview::ItemFactory {
public:
	Ps1OtherSettingsItemFactory() {}
	virtual ~Ps1OtherSettingsItemFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param);
};

class Ps1CustomButtonListItemFactory : public paf::ui::listview::ItemFactory {
public:
	Ps1CustomButtonListItemFactory() {}
	virtual ~Ps1CustomButtonListItemFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param);
};

class Ps1LeftStickPopupItemFactory : public paf::ui::listview::ItemFactory {
public:
	Ps1LeftStickPopupItemFactory() {}
	virtual ~Ps1LeftStickPopupItemFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param);
};

static inline paf::ui::listview::ItemFactory *Ps1MenuCreateTopItemFactory(void)
{
	return new Ps1TopMenuItemFactory();
}

void Ps1MenuSetDiscCount(SceUInt32 discCount);
SceInt32 Ps1MenuGetTopItemCount(void);
SceInt32 Ps1MenuGetTopItemIdByRow(SceInt32 row);
void Ps1MenuClosePageById(CompatMenuRoot *root, const paf::string &pageId);
SceInt32 Ps1CreateScreenThreadEntry(SceSize args, void *argp);

#endif /* PS1_MENU_H */
