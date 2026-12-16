/* paf::IDParam: a resource ID, its name and the name's hash. */
#ifndef PAF_VERSATILEPARAM_IDPARAM_H
#define PAF_VERSATILEPARAM_IDPARAM_H

#include <stddef.h>
#include <stdint.h>
#include <std/string>

namespace paf {

/* the name of an ID known only by its hash (one object, in cache_image.cpp) */
extern const char s_empty_id[];
/* the other empty name, which the widget and page lookups build their IDParam from (plugin.cpp, name ours) */
extern const char s_empty_name[] __attribute__((weak));

class IDParam {
public:
	/* no ID: an empty name of its own, hash 0 (Sony's modules keep it apart from s_empty_name: a
	   string literal, pooled with the module's strings) */
#ifdef PAF_BUILD_2014
	__attribute__((always_inline)) IDParam() : m_id(""), m_idhash(0)
#elif defined(PAF_IDPARAM_NOINLINE_DEFAULT)
	__attribute__((noinline)) IDParam() : m_id(""), m_idhash(0)
#else
	IDParam() : m_id(""), m_idhash(0)
#endif
	{
	}

	IDParam(const char *id)
	{
		if (id == NULL)
			m_idhash = 0;
		else
			SetID(string(id));
	}

	IDParam(const string &id) : m_id(id), m_idhash(ID2IDHash(id))
	{
	}

#ifdef PAF_IDPARAM_INLINE_CSTR_HASH
	__attribute__((always_inline)) IDParam(const char *id, uint32_t idhash)
		: m_id(id), m_idhash(idhash)
#else
	IDParam(const char *id, uint32_t idhash) : m_id(id), m_idhash(idhash)
#endif
	{
	}

	/* an ID known only by its hash, with the empty name (libcdlg_ime's COMDAT copy) */
#ifdef PAF_BUILD_2014
	explicit __attribute__((always_inline)) IDParam(uint32_t idhash)
		: m_id(s_empty_name), m_idhash(idhash)
#elif defined(PAF_IDPARAM_NOINLINE_HASH)
	explicit __attribute__((noinline)) IDParam(uint32_t idhash)
		: m_id(""), m_idhash(idhash)
#else
	explicit IDParam(uint32_t idhash) : m_id(s_empty_name), m_idhash(idhash)
#endif
	{
	}

#if defined(PAF_BUILD_2014) || defined(PAF_IDPARAM_INLINE_COPY_DTOR)
	__attribute__((always_inline)) ~IDParam()
#else
	~IDParam()
#endif
	{
	}

#ifdef PAF_IDPARAM_INLINE_COPY_DTOR
	__attribute__((always_inline)) IDParam(const IDParam &other)
		: m_id(other.m_id), m_idhash(other.m_idhash)
	{
	}
#elif defined(PAF_IDPARAM_NOINLINE_COPY)
	__attribute__((noinline)) IDParam(const IDParam &other)
		: m_id(other.m_id), m_idhash(other.m_idhash)
	{
	}
#endif

	uint32_t ID2IDHash(const string &id);

	void SetID(const string &id)
	{
		m_id = id;
		m_idhash = ID2IDHash(id);
	}

	void SetIDHash(uint32_t idhash)
	{
		m_idhash = idhash;
	}

	IDParam &SetID(const char *id)
	{
		if (id == NULL)
			SetIDHash(0);
		else
			SetID(string(id));
		return *this;
	}

	uint32_t GetIDHash() const
	{
		return m_idhash;
	}

	const string &GetID() const
	{
		return m_id;
	}

	/* IDs differ by their hash */
	bool operator!=(const IDParam &right) const
	{
		return m_idhash != right.m_idhash;
	}

	/* IDs order by their hash */
	bool operator<(const IDParam &right) const
	{
		return m_idhash < right.m_idhash;
	}

	string m_id;
	uint32_t m_idhash;
};

}

/* vector<IDParam>::operator=: emitted by whichever of <std/vector> and this comes second */
#ifdef PAF_STD_VECTOR
PAF_VECTOR_NOINLINE_ASSIGN(IDParam)
#endif

#endif
