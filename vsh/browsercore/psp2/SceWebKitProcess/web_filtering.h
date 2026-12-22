/* The page's window.external.WebFiltering, for Trend Micro's own pages: its functions read and
   set the console's web filtering service. The names are ours; the functions' are Sony's. */
#ifndef SCEWEBKITPROCESS_WEB_FILTERING_H
#define SCEWEBKITPROCESS_WEB_FILTERING_H

#include <webkit/WebView.h>

/* the window object to add to a view */
WebViewJavaScriptObject *CreateWebFilteringObject();
/* the function the page called, with its result */
void CallWebFiltering(WebViewJavaScriptObjectDelegate *delegate, JavaScriptArg *result);

#endif
