/*
 * A JSON text parsed on demand: an object's members are parsed with it, and an array only keeps
 * where its elements are.
 */
#ifndef MAIL_MIDDLEWARE_JSON_VALUE_H
#define MAIL_MIDDLEWARE_JSON_VALUE_H

#include <stddef.h>
#include <scetypes.h>
#include <std/map>
#include <std/string>
#include <std/vector>
#include "mw_types.h"

namespace msgmw {

class JsonValue : public RefObj, public HeapObj {
public:
	enum Type {
		TYPE_NONE	= 0,
		TYPE_ARRAY	= 1,
		TYPE_OBJECT	= 2,
		TYPE_STRING	= 4,
		TYPE_NUMBER	= 8,
		TYPE_BOOL	= 16,
		TYPE_NULL	= 32
	};

	/* the text's first value; a JsonNull when it has none */
	static JsonValue *Parse(const char *text, SceSize size);

	virtual ~JsonValue() {}
	virtual int GetType() const { return TYPE_NONE; }

	paf::string m_name;			/* +0x0C: the member's name */
};

class JsonString : public JsonValue {
public:
	JsonString(const char *begin, const char *end);
	virtual ~JsonString();
	virtual int GetType() const { return TYPE_STRING; }

	paf::string m_value;			/* +0x18 */
};

class JsonBool : public JsonValue {
public:
	explicit JsonBool(bool value);
	virtual ~JsonBool();
	virtual int GetType() const { return TYPE_BOOL; }

	bool m_value;				/* +0x18 */
};

class JsonNumber : public JsonValue {
public:
	explicit JsonNumber(const char *text);
	virtual ~JsonNumber();
	virtual int GetType() const { return TYPE_NUMBER; }

	double m_value;				/* +0x18 */
	SceUInt64 m_integer;			/* +0x20 */
};

class JsonNull : public JsonValue {
public:
	JsonNull();
	virtual ~JsonNull();
	virtual int GetType() const { return TYPE_NULL; }
};

class JsonArray : public JsonValue {
public:
	/* an element's text */
	struct Range {
		Range(const char *first, const char *last) : begin(first), end(last) {}

		const char *begin;
		const char *end;
	};

	explicit JsonArray(const paf::vector<Range> &elements);
	virtual ~JsonArray();
	virtual int GetType() const { return TYPE_ARRAY; }

	paf::vector<Range> m_elements;		/* +0x18 */
};

class JsonObject : public JsonValue {
public:
	typedef paf::map<paf::string, IntrusivePtr<JsonValue> > MemberMap;

	explicit JsonObject(paf::vector<IntrusivePtr<JsonValue> > &members);
	virtual ~JsonObject();
	virtual int GetType() const { return TYPE_OBJECT; }

	/* the member of that name, or a JsonNull */
	IntrusivePtr<JsonValue> GetMember(const char *name);

	MemberMap m_members;			/* +0x18 */
};

}

#endif
