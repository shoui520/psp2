/* Whom the pad's reports go to while a session runs. */
#include "sa.h"

static SaPadListener s_padListener;
static void *s_padListenerArg;

void SaPadSetListener(SaPadListener listener, void *arg)
{
	s_padListener = listener;
	s_padListenerArg = arg;
}
