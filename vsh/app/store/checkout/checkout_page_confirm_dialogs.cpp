/*
 * SceStoreCheckoutPlugin: Confirmation dialog pages
 * CheckoutPage207 (0x81027DC4..0x8102809C, vtable 0x810A84C0),
 * CheckoutPage205 (0x8102809C..0x81028434, vtable 0x810A850C),
 * CheckoutPage203 (0x81028434..0x810287C4, vtable 0x810A8558),
 * CheckoutPage206 (0x810287C4..0x81028E80, vtable 0x810A85A4).
 */
#include "checkout_page_confirm_dialogs.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <rtc.h>
#include <kernel/appmgr.h>
#include <std/string>
#include <std/string.h>
#include <std/stdlib.h>
#include <plugin.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/cdlg/src/msg_dialog/msg_dialog_util.h>
#include <vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_plugin.h>
#include <vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_job.h>
#include "checkout_data.h"
#include "checkout_page_controller.h"
#include "checkout_telephony.h"
#include "checkout_util.h"

typedef void *(*CheckoutFbDialogAllocFunc)(SceSize size);
typedef void (*CheckoutFbDialogFreeFunc)(void *ptr);

extern "C" {
int SceNpSnsFacebook_8CB58B88(int index, CheckoutFbDialogAllocFunc allocFunc,
			      CheckoutFbDialogFreeFunc freeFunc);
int SceNpSnsFacebook_C15158EE(int index);
}

extern void CheckoutFbInnerSetParam(paf::Plugin::InitParam2 *param);
extern void CheckoutFbInnerInit(paf::Plugin *plugin);
extern void CheckoutFbInnerStart(paf::Plugin *plugin);
extern void CheckoutFbInnerStop(paf::Plugin *plugin);
extern void CheckoutFbInnerExit(paf::Plugin *plugin);

struct CheckoutFbBatchFeedData {
	int32_t locale;
	int32_t useDefaultBg;
	int32_t postType;
	int32_t itemCount;
	FbFeedBatchTrophyItem items[16];
};

typedef char CheckoutFbBatchFeedDataSizeCheck[sizeof(CheckoutFbBatchFeedData) == 0x2CD0 ? 1 : -1];

typedef int32_t (*CheckoutFbStartFunc)(int32_t mode, const FbPluginStartParam *param,
				       void (*finishCb)(int32_t result));

struct CheckoutFbDialogInterface {
	CheckoutFbStartFunc Start;
};

static void *CheckoutPage206FbAlloc(SceSize size);
static void CheckoutPage206FbFree(void *ptr);

/* 0x81027DC4 */
CheckoutPage207::CheckoutPage207()
	: CheckoutConfirmDialogBase(false, 0, 0, 1)
{
	paf::wstring title(L"");
	paf::wstring message(GetString(0x02E16068u));
	paf::wstring dateStr;

	SceRtcTick currentTick;
	sceRtcGetCurrentTick(&currentTick);

	CheckoutDownloadData *dlData = CheckoutGetDownloadData();
	int32_t count = (int32_t)dlData->m_items.size();
	uint64_t currentVal = currentTick.tick;
	SceRtcTick expiryTick;
	expiryTick.tick = 0;

	for (int32_t i = 0; i < count; ++i) {
		CheckoutDownloadItem *item = dlData->m_items[i];
		if (i == 0) {
			expiryTick.tick = item->currentDate;
		} else if (expiryTick.tick > item->currentDate) {
			expiryTick.tick = item->currentDate;
		}
	}

	if (expiryTick.tick < currentVal) {
		message = GetString(0x33EA8B31u);
		expiryTick.tick = currentTick.tick;
	}

	dateStr = CheckoutFormatTickDate(&expiryTick);
	message = MsgDialogFormat(message.c_str(), dateStr.c_str(),
				  L"", L"", L"", L"", L"", L"", L"", L"", L"", L"");
	OpenDialog(0, message, title);
}

/* 0x8102802A */
void CheckoutPage207::OnAccept()
{
	SendAnalyticsEvent(20317, "");
	uint64_t maxSize = 0;
	uint64_t freeSize = 0;
	if (sceAppMgrGetDevInfo("ux0:", &maxSize, &freeSize) != 0) {
		CheckoutGetSessionData()->state = 0x8010228Cu;
		RequestPageAction(0x200);
	} else {
		Abort(0);
	}
}

/* 0x8102809C */
CheckoutPage205::CheckoutPage205()
	: CheckoutConfirmDialogBase(false, 0, 0, 1)
{
	m_cartData = CheckoutGetCartData();
	paf::wstring title(L"");
	paf::wstring message = paf::wstring(GetString(0x57DF2A07u)) + paf::wstring(L"\n\n") +
			       GetString(0x905DD1C4u);
	OpenDialog(3, message, title);
}

/* 0x810282A8 */
void CheckoutPage205::OnAccept()
{
	paf::string query = CheckoutPageController::BuildSkuQuery();
	query += "&choice=y";
	SendAnalyticsEvent(20306, query.c_str());
	StartJob(8);
}

/* 0x81028352 */
void CheckoutPage205::OnBack()
{
	paf::string query = CheckoutPageController::BuildSkuQuery();
	query += "&choice=n";
	SendAnalyticsEvent(20306, query.c_str());
	if (!m_isClosing) {
		m_isClosing = true;
		if (!g_checkoutBackDisabled)
			StartJob(10);
	}
}

/* 0x81028434 */
CheckoutPage203::CheckoutPage203()
	: CheckoutConfirmDialogBase(false, 0, 0, 1)
{
	paf::wstring title(L"");
	paf::wstring message(GetString(0x9DC6799Fu));
	paf::wstring limitStr = CheckoutFormatSize(CheckoutTelephonyGetDownloadLimit());
	message = MsgDialogFormat(message.c_str(), limitStr.c_str(),
				  L"", L"", L"", L"", L"", L"", L"", L"", L"", L"");
	OpenDialog(3, message, title);
}

/* 0x810285C2 */
void CheckoutPage203::OnAccept()
{
	SendAnalyticsEvent(20305, "&choice=y");
	NavigateToPage(0, -1);

	bool hasSufficientFunds = ((int32_t)CheckoutGetCartData()->m_subtotal >= 0);
	if (!hasSufficientFunds && !g_checkoutIsSubAccount) {
		CheckoutCartData *cart = CheckoutGetCartData();
		for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
		     it != cart->m_items.end(); ++it) {
			if (((*it)->itemFlags & 4u) != 0) {
				hasSufficientFunds = true;
				break;
			}
		}
		if (!hasSufficientFunds) {
			CheckoutCartData *cart2 = CheckoutGetCartData();
			for (paf::vector<CheckoutCartItem *>::iterator it = cart2->m_items.begin();
			     it != cart2->m_items.end(); ++it) {
				if ((*it)->isDownloadable) {
					CancelImageRequests();
					OpenWaitDialog(paf::wstring(GetString(0x632B6733u)),
						       false, NULL, true);
					StartJob(5);
					return;
				}
			}
			RequestPageAction(0x204);
			return;
		}
	}

	if (CheckoutGetCartData()->m_requiredFunds != 0) {
		bool hasPreorderItem = false;
		CheckoutCartData *cart = CheckoutGetCartData();
		for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
		     it != cart->m_items.end(); ++it) {
			if (((*it)->itemFlags & 4u) != 0) {
				hasPreorderItem = true;
				break;
			}
		}
		if (!hasPreorderItem) {
			StartJob(6);
			return;
		}
	}

	CancelImageRequests();
	OpenWaitDialog(paf::wstring(GetString(0x632B6733u)), false, NULL, true);

	CheckoutCartData *cart = CheckoutGetCartData();
	for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
	     it != cart->m_items.end(); ++it) {
		if ((*it)->isDownloadable) {
			StartJob(4);
			return;
		}
	}
	StartJob(7);
}

/* 0x8102878E */
void CheckoutPage203::OnBack()
{
	SendAnalyticsEvent(20305, "&choice=n");
	if (!m_isClosing) {
		m_isClosing = true;
		if (!g_checkoutBackDisabled)
			Abort(1);
	}
}

/* 0x810287C4 */
CheckoutPage206::CheckoutPage206()
	: CheckoutConfirmDialogBase(true, 0x20267A09u, 0x1F21F754u, 5)
{
	m_cartData = CheckoutGetCartData();
}

/* 0x810287FC */
void CheckoutPage206::OnAccept()
{
	paf::string query = CheckoutPageController::BuildSkuQuery();
	query += "&choice=y";
	SendAnalyticsEvent(20313, query.c_str());

	OpenWaitDialog(paf::wstring(GetString(0x632B6733u)), false, NULL, true);
	PopPage();
	CheckoutGetCartData();

	int ret = SceNpSnsFacebook_8CB58B88(1, CheckoutPage206FbAlloc, CheckoutPage206FbFree);
	if (ret < 0)
		Abort(ret);

	paf::Plugin::InitParam initParam;
	initParam.name = "fb_post_dialog_plugin";
	initParam.resource_file = "vs0:data/external/cdlg/fb_dialog_plugin.rco";
	initParam.caller_name = "store_checkout_plugin";
	initParam.set_param_func = CheckoutFbInnerSetParam;
	initParam.init_func = CheckoutFbInnerInit;
	initParam.start_func = CheckoutFbInnerStart;
	initParam.stop_func = CheckoutFbInnerStop;
	initParam.exit_func = CheckoutFbInnerExit;
	paf::Plugin::LoadAsync(initParam, OnFbPluginLoaded, 0);
}

/* 0x81028A36 */
void CheckoutPage206::OnBack()
{
	paf::string query = CheckoutPageController::BuildSkuQuery();
	query += "&choice=n";
	SendAnalyticsEvent(20313, query.c_str());
	if (!m_isClosing) {
		m_isClosing = true;
		if (!g_checkoutBackDisabled)
			StartJob(10);
	}
}

/* 0x81028B16 */
void CheckoutPage206::OnFbDialogFinished(int32_t result)
{
	if (result != 0) {
		Abort(result);
	} else {
		OpenWaitDialog(paf::wstring(GetString(0x632B6733u)), false, NULL, true);
		StartJob(10);
	}
	paf::Plugin::UnloadAsync("fb_post_dialog_plugin", OnFbPluginUnloaded, 0);
	SceNpSnsFacebook_C15158EE(1);
}

/* 0x81028BBC */
void CheckoutPage206::OnFbPluginLoaded(paf::Plugin *plugin)
{
	SceCommonGuiDialog_BC311DC0(s_dialogId);
	s_dialogId = -1;

	CheckoutFbDialogInterface *iface =
		static_cast<CheckoutFbDialogInterface *>(plugin->GetInterface(1));
	if (iface == NULL)
		return;

	FbPluginStartParam startParam;
	CheckoutFbBatchFeedData feedData;
	sce_paf_memset(&startParam, 0, sizeof(startParam));
	sce_paf_memset(&feedData, 0, sizeof(feedData));

	startParam.feedDataType = 1;
	startParam.feedData = &feedData;

	feedData.locale = CheckoutGetLanguageIndex();
	feedData.useDefaultBg = 1;
	feedData.postType = 3;

	for (uint32_t i = 0; i < CheckoutGetCartData()->m_items.size(); ++i) {
		CheckoutCartItem *item = CheckoutGetCartData()->m_items[i];
		bool include = false;
		int32_t visibility;
		switch (item->skuType) {
		case 1:
			visibility = 0;
			include = true;
			break;
		case 2:
			visibility = 1;
			include = true;
			break;
		case 3:
			visibility = 2;
			break;
		default:
			visibility = 3;
			break;
		}

		int32_t productType = (int32_t)(intptr_t)CheckoutFindProductBySku(item->skuId.c_str());
		int32_t grade;
		switch (productType) {
		case 2:
			grade = 1;
			break;
		case 3:
			grade = 2;
			break;
		default:
			grade = 0;
			break;
		}

		if (include) {
			FbFeedBatchTrophyItem &dst = feedData.items[i];
			dst.visibility = visibility;
			paf::wstring nameW(item->productName.c_str());
			paf::string nameUtf8 = CheckoutWstringToUtf8(nameW);
			sce_paf_strlcpy(dst.story, nameUtf8.c_str(), sizeof(dst.story));
			sce_paf_strlcpy(dst.caption, item->spName.c_str(), 181);
			dst.rating = ((item->itemFlags & 4u) != 0) ? 1 : 0;
			sce_paf_strlcpy(dst.comment, item->priceText.c_str(), 257);
			dst.trophyGrade = grade;
			dst.trophyFlags = (g_checkoutDialogType == 3 &&
					   (g_checkoutFlags & 0x20000000u) != 0) ? 1 : 0;
			++feedData.itemCount;
		}
	}

	startParam.hasBgColor = 1;
	startParam.bgColor.r = 0;
	startParam.bgColor.g = 0;
	startParam.bgColor.b = 0;
	startParam.bgColor.a = 0;

	int32_t ret = iface->Start(3, &startParam, OnFbDialogFinished);
	if (ret < 0) {
		Abort(ret);
		paf::Plugin::UnloadAsync("fb_post_dialog_plugin", OnFbPluginUnloaded, 0);
		SceNpSnsFacebook_C15158EE(1);
	}
}

/* 0x81028E6E */
void CheckoutPage206::OnFbPluginUnloaded(const char *name)
{
	(void)name;
}

/* 0x81028E70 */
static void *CheckoutPage206FbAlloc(SceSize size)
{
	return sce_paf_malloc(size);
}

/* 0x81028E78 */
static void CheckoutPage206FbFree(void *ptr)
{
	sce_paf_free(ptr);
}
