/*
 * SceTwitterDialogPlugin: JSON parser producing LxVariant values.
 */
#ifndef TWITTER_DIALOG_TW_LX_JSON_H
#define TWITTER_DIALOG_TW_LX_JSON_H

#include <stdint.h>
#include <scetypes.h>
#include "../tw_login_dialog/tw_lx.h"
#include "../tw_login_dialog/tw_lx_http.h"
#ifdef TW_LX_JSON_PARSE_BUFFER
#include <common/shared_ptr.h>
#include <file/file.h>
#endif

/* Optional streaming callback invoked when an array element is parsed */
class LxJsonArrayCallback {
public:
	virtual SceInt32 OnArrayElement(const char *const *keyPath, SceUInt32 depth,
					paf::list<LxVariant> *arrayList,
					LxVariant *element)
#ifdef TW_LX_JSON_DEFAULT_ARRAY_CB
	{
		(void)keyPath;
		(void)depth;
		(void)arrayList;
		(void)element;
		return 0;
	}
#else
		= 0;
#endif
	virtual ~LxJsonArrayCallback() {}
};

/* Character reader state for LxJsonParser */
typedef SceInt32 (*LxJsonReadCharFn)(int *outCh, void *ctx);

struct LxJsonStream {
	LxJsonReadCharFn readChar;
	void *ctx;
	LxJsonArrayCallback *arrayCallback;
	int currentChar;
	SceInt32 lastError;
	bool hasPushedBack;
	SceUInt32 depth;
	const char *currentKey;
	const char *keyStack[16];
	LxBuffer numberBuf;
	SceSize numberLen;
	LxBuffer stringBuf;
	SceSize stringLen;
};

/* LxVariant map lookup helpers */
const LxVariant &LxVariantGetMember(const LxVariant &obj, const LxString &key);
LxVariant &LxVariantEnsureMember(LxVariant &obj, const LxString &key);

/* JSON parsing entry points */
bool LxJsonParseValue(LxVariant &outValue, LxJsonStream &stream);
SceInt32 LxJsonParseStream(LxVariant &outValue, LxJsonReadCharFn readChar, void *ctx,
			   LxJsonArrayCallback *arrayCb);
#ifdef TW_LX_JSON_PARSE_BUFFER
SceInt32 LxJsonParseBuffer(LxVariant &outValue, const char *buf, SceSize len,
			   LxJsonArrayCallback *arrayCb);
SceInt32 LxJsonParseHttpFile(LxVariant &outValue, paf::common::SharedPtr<paf::File> file,
			     LxJsonArrayCallback *arrayCb);
#endif
SceInt32 LxJsonParseHttp(LxVariant &outValue, LxHttpRequest &request,
			 LxJsonArrayCallback *arrayCb);

#endif /* TWITTER_DIALOG_TW_LX_JSON_H */
