#include "osk_common.h"
#include "ime_backend_common.h"

ImeUnitKeyHandler *ImeCreateUnitKeyHandler(const ImeBackendCreateParam *param)
{
	ImeUnitKeyHandlerBase *handler = NULL;

	switch (param->backendId) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 4:
	case 5:
	case 6:
	case 7:
	case 8:
	case 9:
	case 10:
	case 11:
	case 12:
	case 15:
	case 21:
	case 22:
		handler = new (ImeGetHeap()) ImeEuropeanBackend(param->backendId);
		break;
	case 13:
		handler = new (ImeGetHeap()) ImeJapaneseBackend();
		break;
	case 14:
		handler = new (ImeGetHeap()) ImeKoreanBackend();
		break;
	case 16:
	case 17:
	case 18:
	case 19:
	case 20:
		handler = new (ImeGetHeap()) ImeChineseBackend(param->backendId);
		break;
	case 23:
		handler = new (ImeGetHeap()) ImeBasicLatinBackend();
		break;
	default:
		return NULL;
	}

	if (handler == NULL)
		return NULL;

	handler->m_framework = param->framework;
	handler->m_mode = param->mode;
	handler->OpenBackend();
	return handler;
}

void ImeDestroyUnitKeyHandler(ImeUnitKeyHandler *handler)
{
	handler->CloseBackend();
	delete handler;
}
