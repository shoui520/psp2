/*
 * SceBgCopyResultBrowser (vs0:app/NPXS10101/eboot.bin): displays background copy error logs
 * read from a "BGCP" binary log file whose path is passed through AppMgr launch parameters.
 */
#ifndef BGCOPY_RESULT_BROWSER_H
#define BGCOPY_RESULT_BROWSER_H

#include <plugin.h>

void bgCopyPluginSetParam(paf::Plugin::InitParam2 *param);
void bgCopyPluginInit(paf::Plugin *plugin);
void bgCopyPluginStart(paf::Plugin *plugin);
void bgCopyPluginStop(paf::Plugin *plugin);
void bgCopyPluginExit(paf::Plugin *plugin);

#endif
