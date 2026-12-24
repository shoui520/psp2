/*
 * KidsAppController (kids_app_controller.h).
 */
#include "kids_app_controller.h"
#include "kids_app_features.h"
#include "kids_app_ratings.h"

using namespace paf;

KidsAppController::KidsAppController(Plugin *plugin) : m_plugin(plugin), m_mainPage(plugin)
{
}

KidsAppController::~KidsAppController()
{
}

int32_t KidsAppController::Initialize(Plugin *plugin)
{
	m_mainPage.OnCreate();
	m_mainPage.AddListener(this);
	return 0;
}

int32_t KidsAppController::Open()
{
	m_mainPage.Open();
	return 0;
}

int32_t KidsAppController::SetCommand(const string &command)
{
	m_mainPage.SetCommand(command);
	return 0;
}

int32_t KidsAppController::Close()
{
	m_mainPage.Close();
	return 0;
}

int32_t KidsAppController::Terminate(Plugin *plugin)
{
	m_mainPage.RemoveListener(this);
	return 0;
}

int32_t KidsAppController::Resume()
{
	return 0;
}

void KidsAppController::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
}
