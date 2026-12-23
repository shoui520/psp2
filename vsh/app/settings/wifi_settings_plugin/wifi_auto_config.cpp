/*
 * SceSettings wifi_settings_plugin — Auto-config controller (0x81140340..0x811405f8 CEX).
 */
#include "wifi_settings_internal.h"

class WifiAutoConfigController {
public:
	WifiAutoConfigController()
		: m_aoss(NULL)
		, m_rakuraku(NULL)
		, m_wps(NULL)
		, m_onFinish(NULL)
		, m_activeMode(0)
	{
	}
	~WifiAutoConfigController() {}

	SceInt32 Finish(SceInt32 result)
	{
		if (m_onFinish != NULL)
			m_onFinish(result);
		return result;
	}

	inline __attribute__((always_inline)) SceInt32 Start(SceInt32 mode, void (*onFinish)(SceInt32));
	void Stop(void);

	static void OnAossFinish(SceInt32 result, void *userData);
	static void OnRakurakuFinish(SceInt32 result, void *userData);
	static void OnWpsFinish(SceInt32 result, void *userData);

private:
	WifiAossController *m_aoss;           /* +0x00 */
	WifiRakurakuController *m_rakuraku;   /* +0x04 */
	WifiWpsController *m_wps;             /* +0x08 */
	void (*m_onFinish)(SceInt32);         /* +0x0c */
	SceInt32 m_activeMode;                /* +0x10 */
};

inline __attribute__((always_inline)) SceInt32 WifiAutoConfigController::Start(SceInt32 mode, void (*onFinish)(SceInt32))
{
	m_onFinish = onFinish;
	if (wifiIsFromSubPage())
		wifiApListInit();

	WifiNetCtl *ctl = WifiNetCtl::GetInstance();
	if (mode == 0) {
		if (ctl->SetNetIfaceMode(1, 0) < 0 || ctl->LockNetCtl() < 0) {
			if (m_onFinish != NULL)
				m_onFinish(-1);
			return 0;
		}
		if (m_wps == NULL)
			m_wps = wifiWpsCreate();
		if (m_wps != NULL)
			wifiWpsStart(m_wps, 1, OnWpsFinish, this);
	} else if (mode == 1) {
		if (ctl->SetNetIfaceMode(1, 0) < 0 || ctl->LockNetCtl() < 0) {
			if (m_onFinish != NULL)
				m_onFinish(-1);
			return 0;
		}
		if (m_aoss == NULL)
			m_aoss = wifiAossCreate();
		if (m_aoss != NULL)
			wifiAossStart(m_aoss, OnAossFinish, this);
	} else if (mode == 2) {
		if (ctl->SetNetIfaceMode(1, 0) < 0 || ctl->LockNetCtl() < 0) {
			if (m_onFinish != NULL)
				m_onFinish(-1);
			return 0;
		}
		if (m_rakuraku == NULL)
			m_rakuraku = wifiRakurakuCreate();
		if (m_rakuraku != NULL)
			wifiRakurakuStart(m_rakuraku, OnRakurakuFinish, this);
	} else if (mode == 3) {
		if (ctl->SetNetIfaceMode(1, 0) < 0 || ctl->LockNetCtl() < 0) {
			if (m_onFinish != NULL)
				m_onFinish(-1);
			return 0;
		}
		if (m_wps == NULL)
			m_wps = wifiWpsCreate();
		if (m_wps != NULL)
			wifiWpsStart(m_wps, 2, OnWpsFinish, this);
	}
	return 0;
}

void WifiAutoConfigController::Stop(void)
{
	if (m_aoss != NULL) {
		wifiAossDestroy(m_aoss);
		m_aoss = NULL;
	}
	if (m_rakuraku != NULL) {
		wifiRakurakuDestroy(m_rakuraku);
		m_rakuraku = NULL;
	}
	if (m_wps != NULL) {
		wifiWpsDestroy(m_wps);
		m_wps = NULL;
	}
}

void WifiAutoConfigController::OnAossFinish(SceInt32 result, void *userData)
{
	WifiAutoConfigController *self = (WifiAutoConfigController *)userData;
	WifiNetCtl::GetInstance()->SetNetIfaceMode(0, 0);
	WifiNetCtl::GetInstance()->UnlockNetCtl();
	if (self->m_onFinish != NULL)
		self->m_onFinish(result);
}

void WifiAutoConfigController::OnRakurakuFinish(SceInt32 result, void *userData)
{
	WifiAutoConfigController *self = (WifiAutoConfigController *)userData;
	WifiNetCtl::GetInstance()->SetNetIfaceMode(0, 0);
	WifiNetCtl::GetInstance()->UnlockNetCtl();
	if (self->m_onFinish != NULL)
		self->m_onFinish(result);
}

void WifiAutoConfigController::OnWpsFinish(SceInt32 result, void *userData)
{
	WifiAutoConfigController *self = (WifiAutoConfigController *)userData;
	WifiNetCtl::GetInstance()->SetNetIfaceMode(0, 0);
	WifiNetCtl::GetInstance()->UnlockNetCtl();
	if (self->m_onFinish != NULL)
		self->m_onFinish(result);
}

WifiAutoConfigController *wifiAutoConfigCreate(void)
{
	return new WifiAutoConfigController();
}

SceInt32 wifiAutoConfigStart(WifiAutoConfigController *ctrl, SceInt32 mode, void (*onFinish)(SceInt32))
{
	if (ctrl == NULL)
		return -1;
	return ctrl->Start(mode, onFinish);
}

void wifiAutoConfigStop(WifiAutoConfigController *ctrl)
{
	if (ctrl != NULL)
		ctrl->Stop();
}

WifiPageHandlerBase *wifiCreateAutoConfigPageHandler(void)
{
	return new WifiPageHandlerBase();
}
