/*
 * lsdb_value.h: LiveSpace DB application attribute value (integer or owned
 * paf::string) shared by livespace_db, shell_svc, and lsdb_job.
 */
#ifndef LSDB_VALUE_H
#define LSDB_VALUE_H

#include <stddef.h>
#include <scetypes.h>
#include <std/map>
#include <std/string>
#include <common/shared_ptr.h>

#define LSDB_VALUE_INTEGER	0
#define LSDB_VALUE_TEXT		1

/* an application parameter's value: a text (owned) or an integer */
struct LsdbValue {
	LsdbValue() : type(LSDB_VALUE_INTEGER), integer(0)
	{
	}

	/* a value of a type, a text one yet without its text */
	explicit LsdbValue(int type) : type(type), text(NULL)
	{
	}

	/* a text value, a copy of text ("" without one) */
	LsdbValue(const paf::string *text) : type(LSDB_VALUE_TEXT),
		text(text != NULL ? new paf::string(*text) : new paf::string(""))
	{
	}

	/* a text value, a copy of text */
	LsdbValue(const paf::string &text) : type(LSDB_VALUE_TEXT), text(new paf::string(text))
	{
	}

	/* a text value of its own */
	LsdbValue(const char *text) : type(LSDB_VALUE_TEXT), text(new paf::string(text))
	{
	}

	LsdbValue(const LsdbValue &other) : type(other.type)
	{
		if (type == LSDB_VALUE_INTEGER)
			integer = other.integer;
		else if (type == LSDB_VALUE_TEXT)
			text = new paf::string(other.text != NULL ? *other.text :
								     paf::string(""));
	}

	/* sets a copy of text, or an integer */
	void SetText(const paf::string &value)
	{
		if (type == LSDB_VALUE_TEXT && text != NULL)
			*text = value;
		else
			text = new paf::string(value);
		type = LSDB_VALUE_TEXT;
	}

	void SetText(const char *value)
	{
		if (type == LSDB_VALUE_TEXT && text != NULL)
			*text = value;
		else
			text = new paf::string(value);
		type = LSDB_VALUE_TEXT;
	}

	void SetInteger(SceInt64 value)
	{
		if (type == LSDB_VALUE_TEXT) {
			delete text;
			text = NULL;
		}
		integer = value;
		type = LSDB_VALUE_INTEGER;
	}

	~LsdbValue()
	{
		if (type == LSDB_VALUE_TEXT) {
			delete text;
			text = NULL;
		}
	}

	int type;
	union {
		SceInt64 integer;
		paf::string *text;
	};
};

/* an application's parameters (tbl_appinfo), by key */
typedef paf::map<unsigned int, LsdbValue> LsdbAppInfo;

/* Sony's build inlines an application's find everywhere */
namespace paf {
template<>
inline _Tree<_Tmap_traits<unsigned int, LsdbValue, less<unsigned int> > >::iterator
_Tree<_Tmap_traits<unsigned int, LsdbValue, less<unsigned int> > >::find(const unsigned int &key)
{
	return iterator(_Find(key));
}
}

#endif /* LSDB_VALUE_H */
