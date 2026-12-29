/*
 * signup_widget_factory.cpp: refcounted registration of ListEdge and
 * PlaneShadow widget factories and ListEdge shader init/term
 * (0x8103ea80..0x8103eb42).
 */
#include <stdint.h>
#include <plugin.h>
#include <widget/factory.h>
#include "signin_ext_internal.h"

using namespace paf;

static int32_t s_factoryRefCount = 0;

void SignupRegisterWidgetFactory(void)
{
	if (s_factoryRefCount++ == 0) {
		Plugin::RegistFactoryTable(g_factoryListEdge.m_name, g_factoryListEdge);
		Plugin::RegistFactoryTable(g_factoryPlaneShadow.m_name, g_factoryPlaneShadow);
		ListEdgeShaderInit();
	}
}

void SignupUnregisterWidgetFactory(void)
{
	if (--s_factoryRefCount == 0) {
		ListEdgeShaderTerm();
		Plugin::RemoveFactoryTable(g_factoryPlaneShadow.m_name);
		Plugin::RemoveFactoryTable(g_factoryListEdge.m_name);
	}
	if (s_factoryRefCount < 0)
		s_factoryRefCount = 0;
}
