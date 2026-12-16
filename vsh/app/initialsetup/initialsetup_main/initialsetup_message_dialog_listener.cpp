/*
 * initialsetup's message dialog listener (see the header).
 */
#include <stddef.h>
#include <plugin.h>
#include "initialsetup_message_dialog_listener.h"

using namespace paf;
using namespace paf::ui;

InitialSetupMessageDialogListener::InitialSetupMessageDialogListener()
{
}

InitialSetupMessageDialogListener::~InitialSetupMessageDialogListener()
{
}

int InitialSetupMessageDialogListener::Method9(MessageDialogParam *param)
{
	(void)param;
	return -1;
}

int InitialSetupMessageDialogListener::Method10(MessageDialogParam *param)
{
	(void)param;
	return -1;
}

int InitialSetupMessageDialogListener::Method11(MessageDialogParam *param)
{
	(void)param;
	return -1;
}

int InitialSetupMessageDialogListener::Method12(MessageDialogParam *param)
{
	m_plugin = Plugin::Find("tel_reg_plugin");
	return AppCommonMessageDialogListener::Method12(param);
}

int InitialSetupMessageDialogListener::Method13(MessageDialogParam *param, void *texts, int arg)
{
	m_plugin = Plugin::Find("tel_reg_plugin");
	return AppCommonMessageDialogListener::Method13(param, texts, arg);
}

int InitialSetupMessageDialogListener::Method14(MessageDialogParam *param,
						const MessageDialogTexts &texts)
{
	(void)param;
	(void)texts;
	return -1;
}

int InitialSetupMessageDialogListener::Method16(MessageDialogParam *param)
{
	return AppCommonMessageDialogListener::Method16(param);
}
