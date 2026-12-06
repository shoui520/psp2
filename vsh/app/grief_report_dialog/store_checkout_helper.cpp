/*
 * StoreCheckoutHelper: loads store_checkout_plugin.suprx on demand and opens
 * the Terms of Service / Code of Conduct page (page 9) (0x81008820..0x81008aef).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <plugin.h>
#include "grief_report_dialog.h"

using namespace paf;

namespace {

struct StoreCheckoutPluginInterface {
	/* not used by the grief dialog */
	void (*reserved)(void);
	void (*close)(void);
	void (*openPage)(int pageId, int option);
	void (*setFinishCallback)(void (*cb)(void));
};

StoreCheckoutHelper *s_storeCheckout = NULL;

} /* namespace */

void StoreCheckoutHelper::Create()
{
	if (s_storeCheckout == NULL) {
		StoreCheckoutHelper *helper = new StoreCheckoutHelper;
		if (helper != NULL)
			helper->m_onUnload = NULL;
		s_storeCheckout = helper;
	}
}

void StoreCheckoutHelper::Destroy()
{
	Plugin *plugin = Plugin::Find("store_checkout_plugin");
	if (plugin != NULL) {
		StoreCheckoutPluginInterface *iface =
			(StoreCheckoutPluginInterface *)plugin->GetInterface(1);
		if (iface != NULL)
			iface->close();
	}
	if (s_storeCheckout != NULL) {
		delete s_storeCheckout;
		s_storeCheckout = NULL;
	}
}

StoreCheckoutHelper *StoreCheckoutHelper::GetInstance()
{
	if (s_storeCheckout == NULL) {
		StoreCheckoutHelper *helper = new StoreCheckoutHelper;
		if (helper != NULL)
			helper->m_onUnload = NULL;
		s_storeCheckout = helper;
	}
	return s_storeCheckout;
}

bool StoreCheckoutHelper::IsLoaded()
{
	return Plugin::Find("store_checkout_plugin") != NULL;
}

void StoreCheckoutHelper::OpenTermsPage(void (*onUnload)(const char *name))
{
	Plugin::InitParam param;
	param.name = "store_checkout_plugin";
	param.resource_file = "vs0:data/external/cdlg/store_checkout_plugin.rco";
	param.caller_name = "__grief_report_dialog_prx__";
	param.draw_priority = 145;
	param.module_file = "vs0:sys/external/store_checkout_plugin.suprx";
	param.module_interface_version = 1;
	param.module_option = 1;
	param.option = 0;

	if (Plugin::Find(param.name.c_str()) != NULL)
		return;

	m_onUnload = onUnload;
	Plugin::LoadAsync(param, OnPluginLoaded, 0);
}

void StoreCheckoutHelper::OnStoreCheckoutFinished()
{
	StoreCheckoutHelper *helper = GetInstance();
	if (helper != NULL)
		Plugin::UnloadAsync("store_checkout_plugin", helper->m_onUnload, 0);
	else
		Plugin::UnloadAsync("store_checkout_plugin", NULL, 0);
}

void StoreCheckoutHelper::OnPluginLoaded(Plugin *plugin)
{
	StoreCheckoutPluginInterface *iface =
		(StoreCheckoutPluginInterface *)plugin->GetInterface(1);
	if (iface != NULL) {
		iface->setFinishCallback(OnStoreCheckoutFinished);
		iface->openPage(9, 0);
	}
}
