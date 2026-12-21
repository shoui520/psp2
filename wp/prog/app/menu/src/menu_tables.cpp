#include "sh_heap.h"
#define WP_NO_STATIC_SINGLETONS
#include "menu.h"

static const char *s_menuHelpPageBase[16][5] = {
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
	{ "firsttouch/fir_helpa01.gxt", "firsttouch/fir_helpa02.gxt", "firsttouch/fir_helpa03.gxt", "firsttouch/fir_helpa04.gxt", "firsttouch/fir_helpa05.gxt" },
};

#define WP_MENU_LOCALE_ROW(L) \
	{ s_menuHelpPageBase[L][4], s_menuHelpPageBase[L][0], s_menuHelpPageBase[L][1], \
	  s_menuHelpPageBase[L][2], s_menuHelpPageBase[L][3], s_menuHelpPageBase[L][4], \
	  s_menuHelpPageBase[L][0], s_menuHelpPageBase[L][1], s_menuHelpPageBase[L][2] }

static const char *s_menuLocaleHelpTable[16][9] = {
	WP_MENU_LOCALE_ROW(0),  WP_MENU_LOCALE_ROW(1),  WP_MENU_LOCALE_ROW(2),  WP_MENU_LOCALE_ROW(3),
	WP_MENU_LOCALE_ROW(4),  WP_MENU_LOCALE_ROW(5),  WP_MENU_LOCALE_ROW(6),  WP_MENU_LOCALE_ROW(7),
	WP_MENU_LOCALE_ROW(8),  WP_MENU_LOCALE_ROW(9),  WP_MENU_LOCALE_ROW(10), WP_MENU_LOCALE_ROW(11),
	WP_MENU_LOCALE_ROW(12), WP_MENU_LOCALE_ROW(13), WP_MENU_LOCALE_ROW(14), WP_MENU_LOCALE_ROW(15),
};

/* 0x8103ed36 */
void wpMenuSetResultTime(WpAppMenu *menu, int appId, uint64_t time)
{
	(void)s_menuLocaleHelpTable;
	menu->setResultTime(appId, time);
}
