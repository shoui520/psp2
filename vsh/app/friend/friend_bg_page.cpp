/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): background page (page_bg).
 */
#include <std/new>
#include <std/string>
#include <versatileparam/idparam.h>
#include "friend_internal.h"

using namespace paf;

namespace {

enum {
	kRcoPageBg = 0x9573096Eu /* page_bg */
};

class FriendBgPage {
public:
	FriendBgPage();
	virtual ~FriendBgPage();

	ui::Scene *m_scene;
};

static FriendBgPage *s_bgPage = NULL;

FriendBgPage::FriendBgPage()
	: m_scene(NULL)
{
	IDParam id("", kRcoPageBg);
	m_scene = FriendPageOpen(id, 1);
}

FriendBgPage::~FriendBgPage()
{
	IDParam id("", kRcoPageBg);
	FriendPageClose(id);
	m_scene = NULL;
}

} // namespace

void FriendBgPageCreate(void)
{
	s_bgPage = new FriendBgPage();
}

void FriendBgPageDestroy(void)
{
	if (s_bgPage != NULL) {
		delete s_bgPage;
		s_bgPage = NULL;
	}
}
