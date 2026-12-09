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
	typedef void (*EmitCallback)(paf::string *out, void *ctx);

	__attribute__((noinline)) FlblJsonValue();
	__attribute__((noinline)) FlblJsonValue(const FlblJsonValue &other);
	__attribute__((noinline)) explicit FlblJsonValue(const paf::string &str);
	__attribute__((noinline)) ~FlblJsonValue();

	__attribute__((noinline)) FlblJsonValue &operator=(const FlblJsonValue &other);

	__attribute__((noinline)) void SetType(int type);
	__attribute__((noinline)) void SetObject(const Map &obj);
	__attribute__((noinline)) void CopyFrom(const FlblJsonValue &other);

	__attribute__((noinline)) void Serialize(paf::string *out, EmitCallback emitCb, void *ctx) const;
	__attribute__((noinline)) void ToString(paf::string *out) const;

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
