/*
 * InfoCache: a list of keyed objects that expire (ScePsnMail 0x810EE3A8..0x810EE9F4).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_INFO_CACHE_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_INFO_CACHE_H

#include <stdint.h>
#include <std/list>
#include <std/memory>
#include <std/string>
#include <std/vector>
#include <common/ref_obj.h>
#include <rtc/rtc.h>
#include "common/include/mail_types.h"

namespace mail {

/* the title ids the NP application server relates to one title */
class AsmInfo : public paf::common::RefObj {
public:
	AsmInfo() : RefObj(), m_objectId(0), m_titleIds() {}
	virtual ~AsmInfo() {}

	uint32_t m_objectId;			/* +0x08 */
	paf::vector<paf::string> m_titleIds;	/* +0x0C (16B) */
};

template<typename T>
class InfoCache : public paf::common::RefObj {
public:
	class Entry : public paf::common::RefObj {
	public:
		Entry() : RefObj(), m_objectId(0), m_key(), m_info() {}
		virtual ~Entry() {}

		uint32_t m_objectId;		/* +0x08 */
		paf::string m_key;		/* +0x0C (12B) */
		uint64_t m_expireTime;		/* +0x18: seconds */
		T m_info;			/* +0x20 */
	};
	typedef paf::list<paf::intrusive_ptr<Entry> > EntryList;

	InfoCache() : RefObj(), m_objectId(0), m_limit(100), m_entries() {}
	virtual ~InfoCache() {}

	int32_t Get(const paf::string &key, T &info);
	void Add(const paf::string &key, uint32_t lifetime, T info);

	/* nothing in this build */
	void Dump(paf::string name) {}

	uint32_t m_objectId;			/* +0x08 */
	uint32_t m_limit;			/* +0x0C */
	EntryList m_entries;			/* +0x10 (12B) */

private:
	static uint64_t GetCurrentSeconds()
	{
		uint64_t tick;

		paf::rtc::GetCurrentTick(&tick);
		return tick / 1000000;
	}

	typename EntryList::iterator Find(const paf::string &key);
	void RemoveExpired();
};

template<typename T>
int32_t InfoCache<T>::Get(const paf::string &key, T &info)
{
	typename EntryList::iterator it = Find(key);

	if (it != typename EntryList::iterator()) {
		paf::intrusive_ptr<Entry> entry = *it;

		if (GetCurrentSeconds() <= entry->m_expireTime) {
			info = entry->m_info;
			return 0;
		}
		m_entries.erase(it);
	}
	return MAIL_ERROR_GENERIC;
}

template<typename T>
void InfoCache<T>::Add(const paf::string &key, uint32_t lifetime, T info)
{
	typename EntryList::iterator it = Find(key);

	if (it != typename EntryList::iterator()) {
		m_entries.erase(it);
	} else {
		if (m_entries.size() >= m_limit)
			RemoveExpired();
		if (m_entries.size() >= m_limit)
			m_entries.pop_back();
	}

	paf::intrusive_ptr<Entry> entry(new Entry());
	entry->m_key = key;
	entry->m_expireTime = GetCurrentSeconds() + lifetime;
	entry->m_info = info;
	m_entries.push_front(entry);
}

template<typename T>
typename InfoCache<T>::EntryList::iterator InfoCache<T>::Find(const paf::string &key)
{
	paf::intrusive_ptr<Entry> entry;

	for (typename EntryList::iterator it = m_entries.begin(); it != m_entries.end(); ++it) {
		entry = *it;
		if (entry->m_key == key)
			return it;
	}
	return typename EntryList::iterator();
}

template<typename T>
void InfoCache<T>::RemoveExpired()
{
	paf::intrusive_ptr<Entry> entry;

	for (typename EntryList::iterator it = m_entries.begin(); it != m_entries.end(); ++it) {
		entry = *it;
		if (GetCurrentSeconds() > entry->m_expireTime)
			it = m_entries.erase(it);
	}
}

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_INFO_CACHE_H */
