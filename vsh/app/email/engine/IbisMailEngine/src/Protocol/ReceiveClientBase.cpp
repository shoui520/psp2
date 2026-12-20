#include "ReceiveClientBase.h"
#include "../IbisMailEngine/PRXMain.h"
#include "../IbisMailEngine/RequestMessageList.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Base64Decoder.h"
#include "../Utility/ByteArrayInputStream.h"
#include "../Utility/ByteArrayOutputStream.h"
#include "../Utility/CharsetConverter.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/File.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/Mutex.h"
#include "../Utility/QuotedPrintableDecoder.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/UTF8Encoder.h"
#include <unicode/ucsdet.h>
extern "C" {
#include <libkernel/libkernel.h>
#include <rtc.h>
}

static IbisMutex s_detectCharsetMutex("SceEmailEngineDetectCharset");

ReceiveClientBase::ReceiveClientBase()
	: m_callback(NULL)
	, m_callbackContext(0)
	, m_cancelled(false)
	, m_accountId(-1)
	, m_folderId(-1)
	, m_messageId(-1)
	, m_statusCode(0)
	, m_messageUid(NULL)
	, m_messageDirectory(NULL)
	, m_lastError(0)
	, m_serverMessage(NULL)
	, m_statusText(NULL)
	, m_mailbox(NULL)
{
}

ReceiveClientBase::~ReceiveClientBase()
{
	m_callback = NULL;
	if (m_messageUid) {
		delete m_messageUid;
		m_messageUid = NULL;
	}
	if (m_messageDirectory) {
		delete m_messageDirectory;
		m_messageDirectory = NULL;
	}
	if (m_serverMessage) {
		delete m_serverMessage;
		m_serverMessage = NULL;
	}
	if (m_statusText) {
		delete m_statusText;
		m_statusText = NULL;
	}
	if (m_mailbox) {
		delete m_mailbox;
		m_mailbox = NULL;
	}
}

EmailMessageStatus *ReceiveClientBase::CreateMessageStatus(const EmailMessage *message)
{
	EmailMessageStatus *status = new EmailMessageStatus();
	status->accountId = m_accountId;
	status->folderId = m_folderId;
	StringBase *sortKey = m_statusText;
	status->messageId = m_statusCode;

	if (sortKey) {
		StringBase *copy = new StringBase(m_statusText);
		if (status->sortKey)
			delete status->sortKey;
		status->sortKey = copy;
	} else if (message) {
		switch (m_targetType) {
		case 2:
		case 3: {
			StringBase *copy = new StringBase(message->fromAddress ? message->fromAddress->GetString() : NULL, -1);
			if (status->sortKey)
				delete status->sortKey;
			status->sortKey = copy;
			break;
		}
		case 0:
		case 1: {
			StringBase *copy = new StringBase(message->references ? message->references->GetString() : NULL, -1);
			if (status->sortKey)
				delete status->sortKey;
			status->sortKey = copy;
			break;
		}
		case 4:
		case 5: {
			StringBase *copy = new StringBase(message->receivedDate ? message->receivedDate->GetString() : NULL, -1);
			if (status->sortKey)
				delete status->sortKey;
			status->sortKey = copy;
			break;
		}
		default: {
			StringBase *copy = new StringBase("", -1);
			if (status->sortKey)
				delete status->sortKey;
			status->sortKey = copy;
			break;
		}
		}
	} else {
		StringBase *copy = new StringBase("", -1);
		if (status->sortKey)
			delete status->sortKey;
		status->sortKey = copy;
	}

	return status;
}

EmailMessage *ReceiveClientBase::LoadMessage(SqliteDatabase *db, int *outError)
{
	*outError = 0;
	IbisAutoPtr<RequestMessageList> req(new RequestMessageList(0));
	IbisAutoPtr<EmailMessage> msg(new EmailMessage());
	int ret = RequestMessageList::GetMessage(db, m_accountId, m_folderId, m_statusCode, msg.Get());
	if (ret < 0) {
		*outError = ret;
		return NULL;
	}
	return msg.Release();
}

int ReceiveClientBase::UpdatePartCharset(SqliteDatabase *db, int accountId, int messageId,
					 int partIndex, const char *charset)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlUpdatePartCharset);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindText(":Charset", charset);
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":MessageID", messageId);
	stmt->BindInt(":PartIndex", partIndex);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return ret < 0 ? ret : 0;
}

int ReceiveClientBase::ConvertCharsetToUtf8(unsigned int charsetId, const StringBase *src, StringBase *out)
{
	if (!src || !out)
		return -1;
	IbisInputStream *stream = new ByteArrayInputStream(src->GetString(), 0, src->GetLength(), false);
	IbisInputStream *ownedRaw = stream;
	CharsetConverter *converter = NULL;
	if (charsetId > 1) {
		converter = new CharsetConverter(stream, static_cast<int>(charsetId));
		stream = converter->GetInputStream(1);
	} else {
		ownedRaw = NULL;
	}
	if (!stream) {
		delete converter;
		delete ownedRaw;
		return -1;
	}
	char buf[1024];
	for (;;) {
		int n = stream->Read(buf, 0, sizeof(buf));
		if (n <= 0)
			break;
		out->Append(buf, n);
	}
	delete stream;
	delete converter;
	delete ownedRaw;
	return 0;
}

const char *ReceiveClientBase::DetectCharset(const StringBase *text)
{
	if (!text)
		return NULL;
	IbisScopedLock lock(&s_detectCharsetMutex);
	UErrorCode err = U_ZERO_ERROR;
	UCharsetDetector *detector = ucsdet_open(&err);
	if (err != U_ZERO_ERROR || !detector)
		return NULL;
	ucsdet_setText(detector, text->GetString(), text->GetLength(), &err);
	if (err != U_ZERO_ERROR) {
		ucsdet_close(detector);
		return NULL;
	}
	const UCharsetMatch *match = ucsdet_detect(detector, &err);
	if (err != U_ZERO_ERROR || !match) {
		ucsdet_close(detector);
		return NULL;
	}
	const char *name = ucsdet_getName(match, &err);
	if (err != U_ZERO_ERROR) {
		ucsdet_close(detector);
		return NULL;
	}
	ucsdet_close(detector);
	return name;
}

static void FlushPlainHeaderBuffer(StringBase *plainBuf, StringBase *result)
{
	if (plainBuf->GetLength() > 0) {
		const char *detected = ReceiveClientBase::DetectCharset(plainBuf);
		if (!detected ||
		    ReceiveClientBase::ConvertCharsetToUtf8(CharsetConverter::GetCharsetId(detected),
							    plainBuf, result) != 0)
			result->Append(plainBuf);
		plainBuf->Clear();
	}
}

StringBase *ReceiveClientBase::DecodeHeaderString(const StringBase *encoded)
{
	if (!encoded)
		return NULL;
	StringBase *result = new StringBase();
	IbisAutoPtr<StringBase> plainBuf(new StringBase());
	IbisAutoPtr<StringBase> rawWord(new StringBase());
	IbisAutoPtr<StringBase> charset(new StringBase());
	IbisAutoPtr<StringBase> textBuf(new StringBase());

	int state = 0;
	int encType = 0;
	int prevKind = 0;
	bool hadSpace = false;

	for (int i = 0; i < encoded->GetLength(); ++i) {
		char ch = encoded->CharAt(i);
		switch (state) {
		case 0:
			if (ch == '=') {
				rawWord->Append(ch);
				state = 1;
			} else if (ch == ' ' || ch == '\t') {
				if (plainBuf->GetLength() > 0) {
					FlushPlainHeaderBuffer(plainBuf.Get(), result);
					prevKind = 1;
				}
				hadSpace = true;
			} else {
				if (hadSpace && prevKind != 0) {
					result->Append(' ');
					hadSpace = false;
				}
				plainBuf->Append(ch);
				prevKind = 1;
			}
			break;
		case 1:
			rawWord->Append(ch);
			if (ch == '?') {
				state = 2;
			} else {
				if (hadSpace && prevKind != 0) {
					result->Append(' ');
					hadSpace = false;
				}
				plainBuf->Append(rawWord->GetString(), -1);
				rawWord->Clear();
				prevKind = 1;
				state = 0;
			}
			break;
		case 2:
			rawWord->Append(ch);
			if (ch == '?') {
				state = 3;
			} else if (ch == ' ' || ch == '\t') {
				if (hadSpace && prevKind != 0) {
					result->Append(' ');
					hadSpace = false;
				}
				FlushPlainHeaderBuffer(plainBuf.Get(), result);
				result->Append(rawWord->GetString(), -1);
				rawWord->Clear();
				charset->Clear();
				prevKind = 1;
				state = 0;
			} else {
				charset->Append(ch);
			}
			break;
		case 3:
			rawWord->Append(ch);
			if (ch == 'B' || ch == 'b' || ch == 'Q' || ch == 'q') {
				encType = ch;
				state = 4;
			} else {
				if (hadSpace && prevKind != 0) {
					result->Append(' ');
					hadSpace = false;
				}
				FlushPlainHeaderBuffer(plainBuf.Get(), result);
				result->Append(rawWord->GetString(), -1);
				rawWord->Clear();
				charset->Clear();
				prevKind = 1;
				state = 0;
			}
			break;
		case 4:
			rawWord->Append(ch);
			if (ch == '?') {
				state = 5;
			} else {
				if (hadSpace && prevKind != 0) {
					result->Append(' ');
					hadSpace = false;
				}
				FlushPlainHeaderBuffer(plainBuf.Get(), result);
				result->Append(rawWord->GetString(), -1);
				rawWord->Clear();
				charset->Clear();
				encType = 0;
				prevKind = 1;
				state = 0;
			}
			break;
		case 5:
			rawWord->Append(ch);
			if (ch == '?')
				state = 6;
			else
				textBuf->Append(ch);
			break;
		default:
			if (ch != '=') {
				if (hadSpace && prevKind != 2)
					result->Append(' ');
				FlushPlainHeaderBuffer(plainBuf.Get(), result);
				result->Append(rawWord->GetString(), -1);
				result->Append(ch);
				rawWord->Clear();
				charset->Clear();
				encType = 0;
				textBuf->Clear();
				hadSpace = false;
				prevKind = 1;
				state = 0;
				break;
			}
			FlushPlainHeaderBuffer(plainBuf.Get(), result);
			if (hadSpace && prevKind == 1)
				result->Append(' ');
			hadSpace = false;
			prevKind = 2;
			if (textBuf->GetLength() > 0) {
				IbisAutoPtr<StringBase> decoded;
				if (encType == 'B' || encType == 'b')
					decoded.Reset(Base64Decoder::DecodeToString(textBuf->GetString(),
										    textBuf->GetLength()));
				else if (encType == 'Q' || encType == 'q')
					decoded.Reset(QuotedPrintableDecoder::DecodeToString(textBuf->GetString(),
											     textBuf->GetLength(),
											     true));
				IbisAutoPtr<StringBase> upperCharset(charset->ToUpperCase());
				int charsetId = CharsetConverter::GetCharsetId(upperCharset.Get());
				if (charsetId == 0) {
					const char *detected = DetectCharset(decoded.Get());
					charsetId = CharsetConverter::GetCharsetId(detected);
				}
				if (ConvertCharsetToUtf8(static_cast<unsigned int>(charsetId),
							 decoded.Get(), result) != 0) {
					result->Append(rawWord->GetString(), -1);
				}
			}
			rawWord->Clear();
			charset->Clear();
			encType = 0;
			textBuf->Clear();
			state = 0;
			break;
		}
	}

	FlushPlainHeaderBuffer(plainBuf.Get(), result);
	if (rawWord->GetLength() > 0) {
		if (hadSpace && prevKind != 2)
			result->Append(' ');
		result->Append(rawWord->GetString(), -1);
	}
	return result;
}

int ReceiveClientBase::SelectNextMessageId(SqliteDatabase *db)
{
	int nextId = 1;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageListSequence());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	if (!rs) {
		stmt->Close();
		db->Unlock();
		return static_cast<int>(0x80106A04u);
	}
	if (rs->Next(&ret)) {
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> seq(rs->GetInt(0, &ret));
		int val = seq->value;
		nextId = (val == -1) ? 1 : (val + 1);
		stmt->Close();
	}
	db->Unlock();
	m_statusCode = nextId;
	return 0;
}

int ReceiveClientBase::MergeCharset(const StringBase *a, const StringBase *b,
				    StringBase *out, bool *matched)
{
	if (!a || !b) {
		*matched = false;
		return 0;
	}
	if (!out) {
		*matched = false;
		return 0;
	}
	int aAscii = a->EqualsIgnoreCase("US-ASCII", -1);
	int bAscii = b->EqualsIgnoreCase("US-ASCII", -1);
	*matched = true;
	if (aAscii == 1 && bAscii == 1) {
		out->Append("US-ASCII", -1);
	} else if (aAscii == 1 && bAscii == 0) {
		out->Append(b);
	} else if (aAscii == 0 && bAscii == 1) {
		out->Append(a);
	} else if (a->EqualsIgnoreCase(b->GetString(), -1)) {
		out->Append(a);
	} else {
		*matched = false;
	}
	return 0;
}

int ReceiveClientBase::CreateMessageDirectory()
{
	char relativePath[256];
	sceClibSnprintf(relativePath, sizeof(relativePath), "message/%02d/%02d",
			m_statusCode / 10000 % 100, m_statusCode / 100 % 100);
	StringBase *directory = new StringBase(g_env.m_workDir);
	directory->Append(relativePath, -1);
	IbisAutoPtr<IbisFile> file(new IbisFile(directory->GetString(), false));
	int ret = 0;
	if (!file->Exists() && !file->Mkdirs())
		ret = file->GetLastError();
	delete m_messageDirectory;
	m_messageDirectory = directory;
	return ret;
}

StringBase *ReceiveClientBase::BuildPartFilePath(int partIndex) const
{
	int messageId = m_statusCode;
	StringBase *path = new StringBase(m_messageDirectory);
	if (path) {
		char leaf[32];
		sceClibSnprintf(leaf, sizeof(leaf), "/%02d.Part.%d.dat", messageId % 100, partIndex);
		path->Append(leaf, -1);
	}
	return path;
}

StringBase *ReceiveClientBase::ParseSentDate(IbisHashtable<StringBase, StringBase> *headers)
{
	static const char *kMonths[12] = {
		"Jan", "Feb", "Mar", "Apr", "May", "Jun",
		"Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
	};
	const char *months[12];
	email_memcpy(months, kMonths, sizeof(months));

	IbisAutoPtr<StringBase> dateKey(new StringBase("DATE", -1));
	StringBase *dateVal = headers->Get(dateKey.Get());
	if (!dateVal) {
		IbisAutoPtr<StringBase> recvKey(new StringBase("RECEIVED", -1));
		dateVal = headers->Get(recvKey.Get());
		if (!dateVal)
			return NULL;
	}

	SceDateTime time;
	email_memset(&time, 0, sizeof(time));
	int tzOffset = 0;
	int step = 0;
	IbisAutoPtr<IbisVector> tokens(dateVal->Split(" "));
	for (int i = 0; i < tokens->GetCount(); ++i) {
		StringBase *tok = static_cast<StringBase *>(tokens->GetAt(i));
		switch (step) {
		case 0:
			if (tok->GetLength() == 1 || tok->GetLength() == 2) {
				time.day = static_cast<unsigned short>(IbisInteger::ParseInt(tok->GetString(), -1));
				++step;
			}
			break;
		case 1:
			if (tok->GetLength() == 3) {
				for (int m = 0; m < 12; ++m) {
					if (email_strcasecmp(tok->GetString(), months[m]) == 0) {
						time.month = static_cast<unsigned short>(m + 1);
						++step;
						break;
					}
				}
			}
			break;
		case 2:
			if (tok->GetLength() == 4) {
				time.year = static_cast<unsigned short>(IbisInteger::ParseInt(tok->GetString(), -1));
				++step;
			}
			break;
		case 3: {
			int colon1 = tok->IndexOf(":", 0);
			if (colon1 != -1) {
				time.hour = static_cast<unsigned short>(IbisInteger::ParseInt(tok->GetString(), colon1));
				int colon2 = tok->IndexOf(":", colon1 + 1);
				if (colon2 == -1) {
					time.minute = static_cast<unsigned short>(
						IbisInteger::ParseInt(tok->GetString() + colon1 + 1,
								      tok->GetLength() - colon1 - 1));
					time.second = static_cast<unsigned short>(IbisInteger::ParseInt("0", -1));
				} else {
					time.minute = static_cast<unsigned short>(
						IbisInteger::ParseInt(tok->GetString() + colon1 + 1,
								      colon2 - colon1));
					time.second = static_cast<unsigned short>(
						IbisInteger::ParseInt(tok->GetString() + colon2 + 1,
								      tok->GetLength() - colon2 - 1));
				}
				++step;
			}
			break;
		}
		case 4:
			if (tok->GetLength() == 5) {
				tzOffset = IbisInteger::ParseInt(tok->GetString() + 1, 4);
				if (tok->GetString()[0] == '+')
					tzOffset = -tzOffset;
				++step;
			}
			break;
		default:
			break;
		}
	}

	if (step != 5)
		return NULL;

	SceRtcTick tick;
	if (sceRtcGetTick(&time, &tick) == 0 &&
	    sceRtcTickAddHours(&tick, &tick, tzOffset / 100) == 0 &&
	    sceRtcTickAddMinutes(&tick, &tick, tzOffset % 100) == 0) {
		sceRtcSetTick(&time, &tick);
	}

	char formatted[20];
	sceClibSnprintf(formatted, sizeof(formatted), "%04d-%02d-%02d %02d:%02d:%02d",
			time.year, time.month, time.day, time.hour, time.minute, time.second);
	return new StringBase(formatted, -1);
}

int ReceiveClientBase::ParsePriority(IbisHashtable<StringBase, StringBase> *headers)
{
	IbisAutoPtr<StringBase> xPrioKey(new StringBase("X-PRIORITY", -1));
	StringBase *val = headers->Get(xPrioKey.Get());
	if (val) {
		int prio = IbisInteger::ParseInt(val->GetString(), -1);
		if (prio <= 0)
			return 1;
		if (prio > 5)
			return 5;
		return prio;
	}
	IbisAutoPtr<StringBase> msPrioKey(new StringBase("X-MSMAIL-PRIORITY", -1));
	val = headers->Get(msPrioKey.Get());
	if (!val)
		return 3;
	if (email_strcasecmp(val->GetString(), "High") == 0)
		return 1;
	if (email_strcasecmp(val->GetString(), "Normal") == 0)
		return 3;
	if (email_strcasecmp(val->GetString(), "Low") == 0)
		return 5;
	return 3;
}

int ReceiveClientBase::UpdatePartDownloadedFlag(SqliteDatabase *db, int partIndex, int flag)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlUpdatePartDownloadedFlag);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	switch (flag) {
	case 1:
		stmt->BindInt(":DownloadedFlag", 1);
		break;
	case -1:
		stmt->BindInt(":DownloadedFlag", -1);
		break;
	case -2:
		stmt->BindInt(":DownloadedFlag", -2);
		break;
	default:
		stmt->BindInt(":DownloadedFlag", 0);
		break;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_statusCode);
	stmt->BindInt(":PartIndex", partIndex);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	db->Unlock();
	return 0;
}

StringBase *ReceiveClientBase::ConvertToUtf8(const StringBase *src, const StringBase *charset, int *outError)
{
	IbisAutoPtr<StringBase> out(new StringBase());
	if (!src || !charset) {
		*outError = -1;
		return NULL;
	}
	*outError = 0;
	if (src->GetLength() <= 0)
		return NULL;

	IbisAutoPtr<ByteArrayInputStream> in(
		new ByteArrayInputStream(src->GetString(), 0, src->GetLength(), false));
	IbisAutoPtr<ByteArrayOutputStream> baos(new ByteArrayOutputStream());
	IbisAutoPtr<UTF8Encoder> encoder(new UTF8Encoder());
	int charsetId = CharsetConverter::GetCharsetId(charset);
	if (charsetId == 0) {
		const char *detected = DetectCharset(src);
		charsetId = CharsetConverter::GetCharsetId(detected);
	}
	encoder->SetSourceCharset(charsetId);
	char buf[16];
	email_memset(buf, 0, sizeof(buf));
	int status = 0;
	for (;;) {
		status = encoder->DecodeChunk(in.Get(), buf, sizeof(buf));
		if (status <= 0)
			break;
		status = baos->Write(buf, 0, status);
		if (status <= 0)
			break;
	}
	in->Close();
	if (status < 0) {
		*outError = status;
		baos->Reset();
		int w = baos->Write(src->GetString(), 0, src->GetLength());
		if (w < -1)
			*outError = w;
	}
	out->Append(baos->GetBuffer(), -1);
	baos->Close();
	return out.Release();
}

int ReceiveClientBase::DecodeRfc2231Value(StringBase **charset, StringBase **lang, bool hasCharset,
					  const StringBase *value, StringBase **outBytes)
{
	if (!*charset || !*lang || !value || !*outBytes)
		return -1;
	int state = hasCharset ? 10 : 0;
	IbisAutoPtr<StringBase> csBuf(new StringBase());
	IbisAutoPtr<StringBase> langBuf(new StringBase());
	int hexByte = 0;

	for (int i = 0; i < value->GetLength(); ++i) {
		char ch = value->CharAt(i);
		if (state == 0) {
			if (ch == '%')
				state = 1;
			else
				(*outBytes)->Append(ch);
		} else if (state == 1) {
			if (ch >= '0' && ch <= '9')
				hexByte = 16 * (ch - '0');
			else if (ch >= 'a' && ch <= 'f')
				hexByte = 16 * (ch - 'a' + 10);
			else if (ch >= 'A' && ch <= 'F')
				hexByte = 16 * (ch - 'A' + 10);
			else
				return -1;
			state = 2;
		} else if (state == 2) {
			if (ch >= '0' && ch <= '9')
				hexByte += ch - '0';
			else if (ch >= 'a' && ch <= 'f')
				hexByte += ch - 'a' + 10;
			else if (ch >= 'A' && ch <= 'F')
				hexByte += ch - 'A' + 10;
			else
				return -1;
			(*outBytes)->Append(static_cast<char>(hexByte));
			state = 0;
		} else if (state == 10) {
			if (ch == '\'') {
				(*charset)->Clear();
				(*charset)->Append(csBuf->GetString(), -1);
				state = 20;
			} else {
				csBuf->Append(ch);
			}
		} else {
			if (ch == '\'') {
				(*lang)->Clear();
				(*lang)->Append(langBuf->GetString(), -1);
				state = 0;
			} else {
				langBuf->Append(ch);
			}
		}
	}
	return 0;
}

StringBase *ReceiveClientBase::GetParameterFileName(const StringBase *paramName,
						    IbisHashtable<StringBase, StringBase> *params)
{
	IbisAutoPtr<StringBase> out(new StringBase());
	StringBase *direct = params->Get(paramName);
	if (direct) {
		out->Append(direct->GetString(), -1);
		return out.Release();
	}

	IbisAutoPtr<StringBase> charset(new StringBase("US-ASCII", -1));
	IbisAutoPtr<StringBase> lang(new StringBase());
	IbisAutoPtr<StringBase> starKey(new StringBase(paramName->GetString(), -1));
	starKey->Append("*", -1);
	StringBase *starVal = params->Get(starKey.Get());
	int err = 0;
	if (starVal) {
		StringBase *csPtr = charset.Get();
		StringBase *langPtr = lang.Get();
		StringBase *outPtr = out.Get();
		err = DecodeRfc2231Value(&csPtr, &langPtr, true, starVal, &outPtr);
		if (err < -1)
			return NULL;
		return ConvertToUtf8(out.Get(), charset.Get(), &err);
	}

	for (int idx = 0;; ++idx) {
		char suffix[3];
		suffix[0] = '*';
		suffix[1] = static_cast<char>('0' + idx);
		suffix[2] = '\0';
		IbisAutoPtr<StringBase> key(new StringBase(paramName->GetString(), -1));
		key->Append(suffix, -1);
		StringBase *val = params->Get(key.Get());
		if (val) {
			StringBase *csPtr = charset.Get();
			StringBase *langPtr = lang.Get();
			StringBase *outPtr = out.Get();
			err = DecodeRfc2231Value(&csPtr, &langPtr, false, val, &outPtr);
			if (err < -1)
				return NULL;
			continue;
		}
		key->Append('*');
		val = params->Get(key.Get());
		if (!val)
			break;
		StringBase *csPtr = charset.Get();
		StringBase *langPtr = lang.Get();
		StringBase *outPtr = out.Get();
		err = DecodeRfc2231Value(&csPtr, &langPtr, idx == 0, val, &outPtr);
		if (err < -1)
			return NULL;
	}
	return ConvertToUtf8(out.Get(), charset.Get(), &err);
}
