/*
 * np_push_ipc_data.cpp
 * Reimplementation of np_push_ipc_data.cpp and np_push_ipc_tlv.cpp
 * (3.650.011-CEX: 0x814037e4..0x81404076).
 */
#include "../np_push_internal.h"
#include <scetypes.h>

extern "C" {
extern SceUInt16 sceNetHtons(SceUInt16 host16);
extern SceUInt16 sceNetNtohs(SceUInt16 net16);
extern void SceNpCommonPs4_108738F2(void *obj);
extern void SceNpCommonPs4_BA23AD76(void *obj);
extern void SceNpCommonPs4_4A1E54C6(void *iter, const void *obj);
extern SceSize SceNpCommonPs4_5F8A1E12(void *iter);
extern void SceNpCommonPs4_74F1FA26(void *iter);
extern int SceNpCommonPs4_4A94BDE6(void *iter, void *dst, SceSize *outSize);
}

namespace sce {
namespace Np {
namespace Push {

static const char *const kNpPushIpcDataFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push\\ipc\\np_push_ipc_data.cpp";
static const char *const kNpPushIpcTlvFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push\\ipc\\np_push_ipc_tlv.cpp";

struct TlvHeader {
	SceUInt16 tag;
	SceUInt16 length;
};

static __attribute__((noinline)) int TlvWriteHeader(SceUInt16 tag, SceUInt16 length, void *dst, SceSize cap, SceSize *outWritten)
{
	if (dst != NULL && cap < sizeof(TlvHeader))
		return (int)0x8055A22Fu;
	TlvHeader *hdr = static_cast<TlvHeader *>(dst);
	SceUInt16 netTag = sceNetHtons(tag);
	if (hdr != NULL)
		sceClibMemcpy_safe(&hdr->tag, &netTag, sizeof(netTag));
	SceUInt16 netLen = sceNetHtons(length);
	if (hdr != NULL)
		sceClibMemcpy_safe(&hdr->length, &netLen, sizeof(netLen));
	if (outWritten != NULL)
		*outWritten = sizeof(TlvHeader);
	return 0;
}

static __attribute__((noinline)) int TlvReadHeader(SceUInt16 expectedTag, SceUInt16 *outLen, const void *src, SceSize srcSize, SceSize *outRead)
{
	if (srcSize < sizeof(TlvHeader))
		return (int)0x8055A22Eu;
	const TlvHeader *hdr = static_cast<const TlvHeader *>(src);
	SceUInt16 netTag = 0;
	SceUInt16 netLen = 0;
	sceClibMemcpy_safe(&netTag, &hdr->tag, sizeof(netTag));
	SceUInt16 tag = sceNetNtohs(netTag);
	sceClibMemcpy_safe(&netLen, &hdr->length, sizeof(netLen));
	SceUInt16 len = sceNetNtohs(netLen);
	*outLen = len;
	if (outRead != NULL)
		*outRead = sizeof(TlvHeader);
	if (tag != expectedTag)
		return (int)0x8055A22Eu;
	if (srcSize < static_cast<SceSize>(len) + sizeof(TlvHeader))
		return (int)0x8055A22Eu;
	return 0;
}

class TlvBase {
public:
	TlvBase(SceUInt16 tag) {
		SceNpCommonPs4_108738F2(this);
		m_tag = tag;
	}
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	virtual ~TlvBase() {
		SceNpCommonPs4_BA23AD76(this);
	}
	virtual SceSize ValueSize() const = 0;
	virtual int Serialize(void *dst, SceSize cap, SceSize *outWritten) const = 0;
	virtual int Unserialize(void *src, SceSize dataSize, SceSize *outRead) = 0;

protected:
	void *m_refData;
	SceUInt16 m_tag;
};

class TlvString : public TlvBase {
public:
	__attribute__((noinline)) TlvString(SceUInt16 tag) : TlvBase(tag), m_str(NULL), m_strLen(0) {}
	virtual ~TlvString() {}
	virtual SceSize ValueSize() const {
		return (m_str != NULL) ? (sceClibStrnlen(m_str, (SceSize)-1) + 1) : 0;
	}
	__attribute__((noinline)) virtual int Serialize(void *dst, SceSize cap, SceSize *outWritten) const {
		SceSize headerWritten = 0;
		int ret = TlvWriteHeader(m_tag, (SceUInt16)ValueSize(), dst, cap, &headerWritten);
		if (ret < 0)
			return ret;
		SceSize len = (m_str != NULL) ? (sceClibStrnlen(m_str, (SceSize)-1) + 1) : 0;
		if (dst != NULL) {
			if (cap - headerWritten < len)
				return (int)0x8055A22Fu;
			sceClibMemcpy_safe((char *)dst + headerWritten, m_str, len);
			*((char *)dst + headerWritten + len) = 0;
		}
		if (outWritten != NULL)
			*outWritten = headerWritten + len;
		return 0;
	}
	virtual int Unserialize(void *src, SceSize dataSize, SceSize *outRead) {
		SceUInt16 len = 0;
		SceSize total = 0;
		int ret = TlvReadHeader(m_tag, &len, src, dataSize, &total);
		if (ret < 0)
			return ret;
		char *str = NULL;
		SceSize strLen = 0;
		if (len != 0) {
			if (dataSize - total < len) {
				SceNpCommonPs4_F50BD96A(sceClibPrintf(
					"Assertion in %s(%s:%d): %s(%s)\n",
					"Unserialize", kNpPushIpcTlvFile, 219,
					"ASSERT", "dataSize-total >= len"));
			}
			str = static_cast<char *>(src) + sizeof(TlvHeader);
			static_cast<char *>(src)[len + 3] = 0;
			strLen = len - 1;
		}
		m_str = str;
		m_strLen = strLen;
		if (outRead != NULL)
			*outRead = len + sizeof(TlvHeader);
		return 0;
	}

	const char *m_str;
	SceSize m_strLen;
};

class TlvDataObj : public TlvBase {
public:
	__attribute__((noinline)) TlvDataObj(SceUInt16 tag) : TlvBase(tag), m_data(NULL) {}
	virtual ~TlvDataObj() {}
	virtual SceSize ValueSize() const {
		if (m_data == NULL)
			return 0;
		SceUInt8 iter[8];
		SceNpCommonPs4_4A1E54C6(iter, m_data);
		SceSize sz = SceNpCommonPs4_5F8A1E12(iter);
		SceNpCommonPs4_74F1FA26(iter);
		return sz;
	}
	__attribute__((noinline)) virtual int Serialize(void *dst, SceSize cap, SceSize *outWritten) const {
		SceSize headerWritten = 0;
		int ret = TlvWriteHeader(m_tag, (SceUInt16)ValueSize(), dst, cap, &headerWritten);
		if (ret < 0)
			return ret;
		SceSize total = headerWritten;
		if (m_data != NULL) {
			SceUInt8 iter[8];
			SceNpCommonPs4_4A1E54C6(iter, m_data);
			SceSize dataLen = SceNpCommonPs4_5F8A1E12(iter);
			if (dst != NULL) {
				if (cap - total < dataLen) {
					SceNpCommonPs4_74F1FA26(iter);
					return (int)0x8055A22Fu;
				}
				SceSize written = 0;
				ret = SceNpCommonPs4_4A94BDE6(iter, (char *)dst + total, &written);
				if (ret < 0) {
					SceNpCommonPs4_74F1FA26(iter);
					return ret;
				}
				if (written != dataLen) {
					SceNpCommonPs4_F50BD96A(sceClibPrintf(
						"Assertion in %s(%s:%d): %s(%s)\n",
						"Serialize", kNpPushIpcTlvFile, 295,
						"ASSERT", "size == dataLen"));
				}
			}
			SceNpCommonPs4_74F1FA26(iter);
			total += dataLen;
		}
		if (outWritten != NULL)
			*outWritten = total;
		return 0;
	}
	virtual int Unserialize(void *src, SceSize dataSize, SceSize *outRead) {
		(void)src; (void)dataSize; (void)outRead;
		return (int)0x8055A200u;
	}

	const void *m_data;
};

struct PushNotificationBlob {
	const void *first;
	struct Item {
		const char *key;
		const void *data;
	} items[10];
};

static __attribute__((noinline)) SceSize CalcItemSize(const PushNotificationBlob::Item *item)
{
	if (item->key == NULL || item->data == NULL)
		return 0;
	TlvString keyTlv(0x1002);
	keyTlv.m_str = item->key;
	TlvDataObj dataTlv(0x1003);
	dataTlv.m_data = item->data;
	return keyTlv.ValueSize() + dataTlv.ValueSize() + 12;
}

static __attribute__((noinline)) SceSize CalcBlobSize(const PushNotificationBlob *blob)
{
	SceSize total = 0;
	if (blob->first != NULL) {
		TlvDataObj firstTlv(0x1001);
		firstTlv.m_data = blob->first;
		total = firstTlv.ValueSize() + 8;
	}
	for (int i = 0; i < 5; i++) {
		total += CalcItemSize(&blob->items[i * 2]);
		total += CalcItemSize(&blob->items[i * 2 + 1]);
	}
	return total;
}

static __attribute__((noinline)) int SerializeFirst(const void *first, void *dst, SceSize cap, SceSize *outWritten)
{
	SceSize total = 0;
	if (first != NULL) {
		TlvDataObj tlv(0x1001);
		tlv.m_data = first;
		int ret = TlvWriteHeader(2, (SceUInt16)(tlv.ValueSize() + 4), dst, cap, outWritten);
		if (ret < 0)
			return ret;
		SceSize hdr = *outWritten;
		ret = tlv.Serialize((char *)dst + hdr, cap - hdr, outWritten);
		if (ret < 0)
			return ret;
		total = hdr + *outWritten;
	}
	*outWritten = total;
	return 0;
}

static __attribute__((noinline)) int SerializeItem(const PushNotificationBlob::Item *item, void *dst, SceSize cap, SceSize *outWritten)
{
	SceSize total = 0;
	if (item->key != NULL && item->data != NULL) {
		TlvString keyTlv(0x1002);
		keyTlv.m_str = item->key;
		TlvDataObj dataTlv(0x1003);
		dataTlv.m_data = item->data;
		int ret = TlvWriteHeader(
			3, (SceUInt16)(keyTlv.ValueSize() + dataTlv.ValueSize() + 8),
			dst, cap, outWritten);
		if (ret < 0)
			return ret;
		SceSize hdr = *outWritten;
		ret = keyTlv.Serialize((char *)dst + hdr, cap - hdr, outWritten);
		if (ret < 0)
			return ret;
		total = hdr + *outWritten;
		ret = dataTlv.Serialize((char *)dst + total, cap - total, outWritten);
		if (ret < 0)
			return ret;
		total += *outWritten;
	}
	*outWritten = total;
	return 0;
}

int NotificationBlobAddFirst(PushNotificationBlob *blob, const void *data)
{
	if (blob == NULL || blob->first != NULL)
		return (int)0x8055A231u;
	blob->first = data;
	return 0;
}

int NotificationBlobAdd(PushNotificationBlob *blob, const char *key, const void *data)
{
	for (int i = 0; i < 10; i++) {
		if (blob->items[i].key == NULL) {
			blob->items[i].key = key;
			blob->items[i].data = data;
			return 0;
		}
	}
	return (int)0x8055A230u;
}

int NotificationBlobSerialize(PushNotificationBlob *blob, int dstAddr, int cap, SceUInt32 *outSize)
{
	void *dst = reinterpret_cast<void *>(dstAddr);
	SceSize capSz = static_cast<SceSize>(cap);
	SceSize written = 0;
	int ret = TlvWriteHeader(1, (SceUInt16)CalcBlobSize(blob), dst, capSz, &written);
	if (ret < 0)
		return ret;
	SceSize total = written;
	ret = SerializeFirst(blob->first, (char *)dst + total, capSz - total, &written);
	if (ret < 0)
		return ret;
	total += written;
	for (int i = 0; i < 10; i++) {
		ret = SerializeItem(&blob->items[i], (char *)dst + total, capSz - total, &written);
		if (ret < 0)
			return ret;
		total += written;
	}
	if (total != CalcBlobSize(blob) + 4) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Build", kNpPushIpcDataFile, 122,
			"ASSERT", "total == Size()"));
	}
	*outSize = total;
	return 0;
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
