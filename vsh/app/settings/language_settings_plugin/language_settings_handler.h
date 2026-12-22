#ifndef _LANGUAGE_SETTINGS_HANDLER_H_
#define _LANGUAGE_SETTINGS_HANDLER_H_

#include <scetypes.h>
#include <plugin.h>

void languageSettingsPluginInit(paf::Plugin *plugin);
void languageSettingsPluginStart(paf::Plugin *plugin);
void languageSettingsPluginStop(paf::Plugin *plugin);

SceUInt64 languageSettingsGetImeLanguage(int langId);
SceUInt32 languageSettingsGetImeSupportedLang(int langId);
void languageSettingsShowWaitDialog(void (*closeCallback)(void *userData),
				    void *userData, float minDisplayMs);
void languageSettingsCloseWaitDialog();

#endif /* _LANGUAGE_SETTINGS_HANDLER_H_ */
