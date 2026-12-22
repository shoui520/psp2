#include <kernel/regmgr.h>
#include <locale_format/locale_format.h>
#include <resource/resource/resource_obj.h>
#include <std/string.h>
#include "message_text.h"
#include "mw_util.h"

namespace msgmw {

MessageText::MessageText(UserSession *session) : m_session(session)
{
}

MessageText::~MessageText()
{
}

int MessageText::Init()
{
	m_language = -1;

	paf::resource::ResourceObj::Option option;
	paf::resource::ResourceObj resource("vs0:app/NPXS10063/grpmsg_middleware.rco", &option);
	int language;

	if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &language) != 0)
		return MSG_ERROR_NOT_FOUND;
	if (ScePafResource_42E4E566(&resource, language, NULL) != 0)
		return MSG_ERROR_INIT_FAILED;
	m_language = language;

	struct {
		paf::wstring *text;
		SceUInt32 id;
	} texts[] = {
		{&m_newMessages,	0x383C9B4D},
		{&m_partyInvitation,	0xC23AFDB4},
		{&m_newMessage,		0x6EE6B766},
		{&m_welcomeSubject,	0x81FD65CE},
		{&m_welcomeBody,	0xF38729BE},
		{&m_welcomeSender,	0x948CE822},
	};

	for (SceUInt32 i = 0; i < sizeof(texts) / sizeof(texts[0]); ++i) {
		const wchar_t *text = NULL;
		uint32_t length = 0;

		if (resource.GetString(texts[i].id, &text, &length) != 0)
			return MSG_ERROR_NOT_FOUND;
		*texts[i].text = text;
	}
	return 0;
}

void MessageText::Term()
{
}

int MessageText::GetText(int text, paf::string *out, const char *arg)
{
	paf::wstring format;

	switch (text) {
	case TEXT_NEW_MESSAGES:
		format = m_newMessages;
		break;
	case TEXT_PARTY_INVITATION:
		format = m_partyInvitation;
		break;
	case TEXT_NEW_MESSAGE:
		format = m_newMessage;
		break;
	case TEXT_WELCOME_SUBJECT:
		format = m_welcomeSubject;
		break;
	case TEXT_WELCOME_BODY:
		format = m_welcomeBody;
		break;
	case TEXT_WELCOME_SENDER:
		format = m_welcomeSender;
		break;
	default:
		return MSG_ERROR_INVALID_TEXT;
	}

	if (arg != NULL)
		format = vshFormatMessage(format.c_str(), Utf8ToUtf16(arg).c_str());
	*out = Utf16ToUtf8(format);
	return 0;
}

int MessageText::GetImage(SceUInt32 id, IntrusivePtr<Buffer> *image)
{
	paf::resource::ResourceObj::Option option;
	paf::resource::ResourceObj resource("vs0:app/NPXS10063/grpmsg_middleware.rco", &option);

	_ZN3paf8resource11ResourceObj16LoadTextureTableEjPNS_6memory13HeapAllocatorE(&resource, 0, NULL);

	void *data = NULL;
	uint32_t size = 0;
	uint32_t type = 0;
	int err = resource.GetTextureFromBuffer(id, &data, &size, &type);

	if (err == 0 && size != 0) {
		*image = new Buffer(size);
		if ((*image)->m_size >= size)
			sce_paf_memcpy((*image)->m_data, data, size);
	}
	_ZN3paf8resource11ResourceObj18UnloadTextureTableEPNS_6memory13HeapAllocatorE(&resource, NULL);
	return err;
}

}
