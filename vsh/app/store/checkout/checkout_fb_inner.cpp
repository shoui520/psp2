/*
 * SceStoreCheckoutPlugin: Embedded Facebook post dialog inner plugin lifecycle
 * (0x81031E20..0x81031F4C).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <framework.h>
#include <plugin.h>
#include <vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_plugin.h>
#include <vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_controller.h>

using namespace paf;

static Plugin *s_fbPlugin = NULL;
static FbDialogBase *s_controller = NULL;
static int32_t s_savedLocale = -1;
static FbDialogFinishCallback s_finishCallback = NULL;

static SceInt32 StartFbDialog(SceInt32 mode, const FbPluginStartParam *param,
			      FbDialogFinishCallback cb);

static FbDialogPluginInterface s_pluginInterface = {
	StartFbDialog
};

static void FinishTrampoline(SceInt32 result, SceInt32 internalResult,
			     const SceNpSnsFacebookLongAccessTokenResult *token)
{
	if (s_finishCallback != NULL)
		s_finishCallback(result, internalResult, token);
}

static __attribute__((noinline)) void FbInitDebug()
{
}

static __attribute__((noinline)) void FbCleanupHook()
{
}

void CheckoutFbInnerSetParam(Plugin::InitParam2 *param)
{
	param->draw_priority = 90;
}

void CheckoutFbInnerInit(Plugin *plugin)
{
	FbInitDebug();
	s_savedLocale = Framework::Instance()->GetLocale();
	s_fbPlugin = plugin;
	s_finishCallback = NULL;
	plugin->SetInterface(1, &s_pluginInterface);
}

void CheckoutFbInnerStart(Plugin *plugin)
{
	(void)plugin;
}

void CheckoutFbInnerStop(Plugin *plugin)
{
	if (s_controller != NULL)
		s_controller->Abort();
	plugin->PageCloseAll();
}

void CheckoutFbInnerExit(Plugin *plugin)
{
	(void)plugin;
	if (s_controller != NULL) {
		s_controller->WaitEnd();
		delete s_controller;
	}
	s_controller = NULL;
	FbCleanupHook();
	Framework::Instance()->SetCommonResourceLocale(static_cast<Locale>(s_savedLocale));
	s_savedLocale = -1;
}

static SceInt32 StartFbDialog(SceInt32 mode, const FbPluginStartParam *param,
			      FbDialogFinishCallback cb)
{
	s_finishCallback = cb;
	if (mode != 3)
		return FB_DIALOG_ERROR_INVALID_STATE;
	s_controller = new FbFeedController();
	if (s_controller == NULL)
		return FB_DIALOG_ERROR_NO_MEMORY;
	return s_controller->Start(param, s_fbPlugin, FinishTrampoline);
}

void FbSetPluginLocale(Plugin *plugin, int locale)
{
	if (locale != -1) {
		if (plugin != NULL)
			plugin->SetLocale(static_cast<Locale>(locale));
		Framework::Instance()->SetCommonResourceLocale(static_cast<Locale>(locale));
	}
}

const wchar_t *FbGetPluginString(Plugin *plugin, const IDParam &id)
{
	if (plugin != NULL)
		return plugin->GetString(id);
	return NULL;
}

int FbGetAccountEmail(int *hasEmail, FbAccountId *account, int index)
{
	int ret;

	*hasEmail = 0;
	if (account == NULL)
		return SNSFB_ERR_INVALID_ARGUMENT;
	ret = SceNpSnsFacebook_5069C04E(index, account->email, sizeof(account->email));
	if (ret >= 0)
		*hasEmail = (account->email[0] != '\0');
	return ret;
}

int FbIsRetryableError(int err)
{
	switch (err) {
	case SNSFB_ERR_AUTH_09:
	case SNSFB_ERR_AUTH_0A:
	case SNSFB_ERR_SERVER_0B:
	case SNSFB_ERR_FB_13:
	case SNSFB_ERR_FB_14:
	case SNSFB_ERR_FB_15:
	case SNSFB_ERR_FB_16:
	case SNSFB_ERR_FB_17:
	case SNSFB_ERR_FB_18:
		return 1;
	default:
		return 0;
	}
}

int FbConvertError(int err)
{
	if (err < 0) {
		switch (err) {
		case SNSFB_ERR_ALREADY_INITIALIZED:
			return SCE_NP_SNS_FB_ERROR_ALREADY_INITIALIZED;
		case SNSFB_ERR_NOT_INITIALIZED:
			return SCE_NP_SNS_FB_ERROR_NOT_INITIALIZED;
		case SNSFB_ERR_INVALID_ARGUMENT:
			return SCE_NP_SNS_FB_ERROR_INVALID_ARGUMENT;
		case SNSFB_ERR_OUT_OF_MEMORY:
			return SCE_NP_SNS_FB_ERROR_OUT_OF_MEMORY;
		case SNSFB_ERR_EXCEEDS_MAX:
			return SCE_NP_SNS_FB_ERROR_EXCEEDS_MAX;
		case SNSFB_ERR_ABORTED:
			return SCE_NP_SNS_FB_ERROR_ABORTED;
		case SNSFB_ERR_REQUEST_FAILED:
		case SNSFB_ERR_SERVER_08:
		case SNSFB_ERR_SERVER_0B:
		case SNSFB_ERR_FB_13:
		case SNSFB_ERR_FB_14:
		case SNSFB_ERR_FB_15:
		case SNSFB_ERR_FB_16:
		case SNSFB_ERR_FB_17:
		case SNSFB_ERR_FB_18:
			return SCE_NP_SNS_FB_ERROR_SERVER;
		case SNSFB_ERR_AUTH_09:
		case SNSFB_ERR_AUTH_0A:
			return SCE_NP_SNS_FB_ERROR_AUTH;
		case SNSFB_ERR_NOT_SIGNIN:
			return SCE_NP_SNS_FB_ERROR_NOT_SIGNIN;
		case SNSFB_ERR_ACCESS_NOT_ALLOWED:
			return SCE_NP_SNS_FB_ERROR_ACCESS_NOT_ALLOWED;
		case SNSFB_ERR_ACCOUNT_NOT_BOUND:
			return SCE_NP_SNS_FB_ERROR_ACCOUNT_NOT_BOUND;
		case SNSFB_ERR_CONFIG_DISABLED:
			return SCE_NP_SNS_FB_ERROR_CONFIG_DISABLED;
		case SNSFB_ERR_CANCELED_BY_SYSTEM:
			return SCE_NP_SNS_FB_ERROR_CANCELED_BY_SYSTEM;
		case SNSFB_ERR_CHAT_RESTRICTION:
			return SCE_NP_SNS_FB_ERROR_CHAT_RESTRICTION;
		default:
			return err;
		}
	}
	return err;
}
