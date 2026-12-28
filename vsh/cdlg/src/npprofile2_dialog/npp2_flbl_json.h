/*
 * npp2_flbl_json.h: SceNpFLBLWebApiWrapper tagged JSON value and serializer
 * (0x81021cf0..0x81022b6c, 0x81060334..0x81060a0c).
 */
#ifndef NPP2_FLBL_JSON_H
#define NPP2_FLBL_JSON_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/list>
#include <std/map>
#include <std/string>

namespace npp2 {

class FlblJsonValue {
public:
	enum Type {
		TYPE_NULL   = 0,
		TYPE_BOOL   = 1,
		TYPE_INT64  = 2,
		TYPE_UINT64 = 3,
		TYPE_DOUBLE = 4,
		TYPE_STRING = 5,
		TYPE_LIST   = 6,
		TYPE_MAP    = 7
	};

	typedef paf::list<FlblJsonValue> List;
	typedef paf::map<paf::string, FlblJsonValue> Map;
#if defined(NPP2_FLBL_JSON_EMIT_STATUS)
	typedef int (*EmitCallback)(paf::string *out, void *ctx);
#else
	typedef void (*EmitCallback)(paf::string *out, void *ctx);
#endif

	__attribute__((noinline)) FlblJsonValue();
	__attribute__((noinline)) FlblJsonValue(const FlblJsonValue &other);
	__attribute__((noinline)) explicit FlblJsonValue(const paf::string &str);
#ifdef NPP2_FLBL_JSON_ENABLE_ARRAY_UINT64
	__attribute__((noinline)) explicit FlblJsonValue(uint64_t value);
#endif
	__attribute__((noinline)) ~FlblJsonValue();

#ifdef NPP2_FLBL_JSON_INLINE_ASSIGN
	inline __attribute__((always_inline)) FlblJsonValue &operator=(const FlblJsonValue &other)
	{
		CopyFrom(other);
		return *this;
	}
#else
	__attribute__((noinline)) FlblJsonValue &operator=(const FlblJsonValue &other);
#endif

	__attribute__((noinline)) void SetType(int type);
#ifdef NPP2_FLBL_JSON_ENABLE_ARRAY_UINT64
	__attribute__((noinline)) void SetArray(const List &arr);
#endif
	__attribute__((noinline)) void SetObject(const Map &obj);
	__attribute__((noinline)) void CopyFrom(const FlblJsonValue &other);

	__attribute__((noinline)) void Serialize(paf::string *out, EmitCallback emitCb, void *ctx) const;
	__attribute__((noinline)) void ToString(paf::string *out) const;
#ifdef NPP2_FLBL_JSON_ENABLE_PARSE
	__attribute__((noinline)) const FlblJsonValue &operator[](size_t index) const;
	__attribute__((noinline)) const FlblJsonValue &operator[](const char *key) const;
	__attribute__((noinline)) int Parse(const char *data, size_t len);
#endif

	int m_type;
	uint32_t m_padding;
	union {
		bool boolVal;
		int64_t intVal;
		uint64_t uintVal;
		double doubleVal;
		paf::string *strVal;
		List *listVal;
		Map *mapVal;
	} m_value;
};

typedef char FlblJsonValueSizeCheck[sizeof(FlblJsonValue) == 16 ? 1 : -1];

} /* namespace npp2 */

#endif /* NPP2_FLBL_JSON_H */
