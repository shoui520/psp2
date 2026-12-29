#include <common/char_encoding.h>
#include <std/string.h>
#include "signup_account_models.h"

using namespace paf;

extern "C" {
int32_t SceNpCommerce2_C28139BD(void *ctx, const void *buf, uint32_t size);
int32_t SceNpCommerce2_1A37B2BA(const void *ctx, uint32_t index, void *out);
}

struct SignupSecQuestionEntry {
	int32_t id;
	paf::wstring text;
};

struct NpCommerceSecQuestionListCtx {
	uint8_t opaque[0x5C];
	uint32_t count;
};

struct NpCommerceSecQuestionEntry {
	uint8_t opaque[0x5C];
	int32_t id;
	const char *text;
};

static paf::vector<SignupSecQuestionEntry> s_secQuestions;

int32_t StatusListModel::GetCount()
{
	return static_cast<int32_t>(s_secQuestions.size());
}

const wchar_t *StatusListModel::GetLabel(int32_t index)
{
	if (index < 0 || index >= GetCount())
		return NULL;
	return s_secQuestions[static_cast<size_t>(index)].text.c_str();
}

int32_t StatusListModel::GetQuestionId(int32_t index)
{
	if (index < 0 || index >= GetCount())
		return -1;
	return s_secQuestions[static_cast<size_t>(index)].id;
}

void SignupSecQuestionsClear()
{
	s_secQuestions.clear();
}

int32_t SignupSecQuestionsLoad(const void *buf, uint32_t size)
{
	SignupSecQuestionsClear();
	NpCommerceSecQuestionListCtx listCtx;
	int32_t ret = SceNpCommerce2_C28139BD(&listCtx, buf, size);
	if (ret < 0)
		return ret;
	if (s_secQuestions.capacity() < listCtx.count)
		s_secQuestions.reserve(listCtx.count);
	for (uint32_t i = 0; i < listCtx.count; ++i) {
		NpCommerceSecQuestionEntry entry;
		ret = SceNpCommerce2_1A37B2BA(&listCtx, i, &entry);
		if (ret < 0)
			return ret;
		SignupSecQuestionEntry dst;
		dst.id = entry.id;
		paf::common::Utf8ToUtf16(entry.text, &dst.text);
		s_secQuestions.push_back(dst);
	}
	return 0;
}

int32_t SignupSecQuestionsGetId(int32_t index)
{
	if (index < 0 || static_cast<size_t>(index) >= s_secQuestions.size())
		return -1;
	return s_secQuestions[static_cast<size_t>(index)].id;
}
