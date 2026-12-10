/*
 * The settings pages (..0x8101d186): the pages built from a settings XML's elements, and what
 * they know of the UI.
 */
#include <stddef.h>
#include "page_stack.h"

PageStack *g_pageStack = NULL;
UIManagerCallbacks *g_pageCallbacks = NULL;
SettingsXmlParser *g_pageParser = NULL;
paf::Plugin *g_pagePlugin = NULL;

void pageSetContext(PageStack *stack, UIManagerCallbacks *callbacks, SettingsXmlParser *parser,
		    paf::Plugin *plugin)
{
	g_pageStack = stack;
	g_pageCallbacks = callbacks;
	g_pageParser = parser;
	g_pagePlugin = plugin;
}
