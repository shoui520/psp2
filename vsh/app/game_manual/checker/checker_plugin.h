/* The functions of the checker's plugin, which the application gives paf itself. */
#ifndef CHECKER_CHECKER_PLUGIN_H
#define CHECKER_CHECKER_PLUGIN_H

#include <plugin.h>

void CheckerSetParam(paf::Plugin::InitParam2 *param);
void CheckerInit(paf::Plugin *plugin);
void CheckerStart(paf::Plugin *plugin);
void CheckerStop(paf::Plugin *plugin);
void CheckerExit(paf::Plugin *plugin);

#endif
