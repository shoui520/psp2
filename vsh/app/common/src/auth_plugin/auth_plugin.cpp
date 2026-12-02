/*
 * AuthPlugin: top-level controller/view/model coordinator (0x8100031C..0x810006E2).
 */
#include <stddef.h>
#include <stdint.h>
#include "auth_plugin.h"

AuthPlugin::AuthPlugin()
	: m_controller(NULL), m_view(NULL), m_callback(NULL), m_userData(NULL)
{
}

AuthPlugin::~AuthPlugin()
{
	if (m_controller != NULL)
		delete m_controller;
	if (m_view != NULL)
		delete m_view;
}

void AuthPlugin::Init(paf::Plugin *plugin)
{
	ParentalPasscodeModel::Instance()->Load();
	ScreenLockPasscodeModel::Instance()->Load();
}

void AuthPlugin::Start(paf::Plugin *plugin)
{
}

void AuthPlugin::Stop(paf::Plugin *plugin)
{
}

void AuthPlugin::Term(paf::Plugin *plugin)
{
	if (m_controller != NULL) {
		delete m_controller;
		m_controller = NULL;
	}
	if (m_view != NULL) {
		delete m_view;
		m_view = NULL;
	}
	ParentalPasscodeModel::Destroy();
	ScreenLockPasscodeModel::Destroy();
}

int32_t AuthPlugin::CreateController(int16_t mode, AuthView *view, PasscodeModel *model,
				     AuthController **out, int32_t priority)
{
	switch (mode) {
	case 0:
		*out = new SetPasscodeController(view, model, this, priority);
		return 0;
	case 1:
		*out = new ChangePasscodeController(view, model, this, priority);
		return 0;
	case 2:
		*out = new VerifyPasscodeController(view, model, this, priority);
		return 0;
	default:
		*out = NULL;
		return -2;
	}
}

int32_t AuthPlugin::CreateView(int16_t type, AuthView **out, float timeout)
{
	switch (type) {
	case 0:
	case 1:
		*out = new DialogAuthView(timeout);
		return 0;
	case 2:
		*out = new PageAuthView(timeout);
		return 0;
	default:
		*out = NULL;
		return -2;
	}
}

int32_t AuthPlugin::StartLockScreen(int16_t type, int16_t mode, AuthResultCallback cb,
				    void *userData)
{
	PasscodeModel *model;
	int32_t err;

	if (mode != 2)
		return -2;

	switch (type) {
	case 0:
		model = ParentalPasscodeModel::Instance();
		err = 0;
		break;
	case 1:
	case 2:
		model = ScreenLockPasscodeModel::Instance();
		err = 0;
		break;
	default:
		model = NULL;
		err = -2;
		break;
	}
	if (err != 0)
		return err;

	if (m_view != NULL)
		delete m_view;
	err = CreateView(type, &m_view, 0.0f);
	if (err != 0)
		return err;

	if (m_controller != NULL)
		delete m_controller;
	err = CreateController(mode, m_view, model, &m_controller, 27);
	if (err != 0)
		return err;

	if (model->IsLockedOut())
		return -5;

	m_view->SetListener(m_controller);
	m_callback = cb;
	m_userData = userData;
	static_cast<VerifyPasscodeController *>(m_controller)->EnableLockoutTracking();
	m_controller->Start();
	return 0;
}

int32_t AuthPlugin::StartDialog(int16_t type, int16_t mode, AuthResultCallback cb, void *userData)
{
	PasscodeModel *model;
	int32_t err;

	switch (type) {
	case 0:
		model = ParentalPasscodeModel::Instance();
		err = 0;
		break;
	case 1:
	case 2:
		model = ScreenLockPasscodeModel::Instance();
		err = 0;
		break;
	default:
		model = NULL;
		err = -2;
		break;
	}
	if (err != 0)
		return err;

	if (m_view != NULL)
		delete m_view;
	err = CreateView(type, &m_view, 15000.0f);
	if (err != 0)
		return err;

	if (m_controller != NULL)
		delete m_controller;
	err = CreateController(mode, m_view, model, &m_controller, -1);
	if (err != 0)
		return err;

	m_view->SetListener(m_controller);
	m_callback = cb;
	m_userData = userData;
	return m_controller->Start();
}

int32_t AuthPlugin::StartAuth(int16_t type, int16_t mode, AuthResultCallback cb, void *userData)
{
	switch (type) {
	case 0:
	case 1:
		return StartDialog(type, mode, cb, userData);
	case 2:
		return StartLockScreen(type, mode, cb, userData);
	default:
		return -2;
	}
}

void AuthPlugin::CancelAuth()
{
	if (m_controller != NULL)
		m_controller->Finish(2);
}

int32_t AuthPlugin::IsPasscodeSet(int16_t type, bool *out)
{
	PasscodeModel *model;

	switch (type) {
	case 0:
		model = ParentalPasscodeModel::Instance();
		break;
	case 1:
	case 2:
		model = ScreenLockPasscodeModel::Instance();
		break;
	default:
		*out = false;
		return -2;
	}
	*out = model->IsSet();
	return 0;
}

void AuthPlugin::OnAuthComplete(int32_t result)
{
	if (m_callback != NULL)
		m_callback(result, m_userData);
}
