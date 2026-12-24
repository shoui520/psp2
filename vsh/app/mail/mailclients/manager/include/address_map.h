/*
 * Address and AddressMap (SceGrpMsgAddressMap, 0x810351F8..0x81035F58).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_ADDRESS_MAP_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_ADDRESS_MAP_H

#include <stdint.h>
#include <std/string>
#include <widget/core/handler.h>
#include <widget/core/event.h>
#include <std/vector>
#include <std/map>
#include <std/memory>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include "common/include/mail_types.h"
#include "controller/include/mail_event.h"

namespace mail {

struct CaseInsensitiveLess {
	bool operator()(const paf::string &lhs, const paf::string &rhs) const;
};


class AddressMap : public MailEventObserver {
public:
	AddressMap();
	virtual ~AddressMap();

	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);

	void RefreshAll(bool connected);
	paf::intrusive_ptr<Address> GetOrAdd(paf::intrusive_ptr<Address> addr);
	paf::intrusive_ptr<Address> Find(const paf::string &onlineId);
	void Remove(paf::intrusive_ptr<Address> addr);
	void RemoveList(const paf::vector<paf::string> &onlineIds);

private:
	uint32_t m_reserved;						/* +0x08 */
	paf::map<paf::string, paf::intrusive_ptr<Address>,
		 CaseInsensitiveLess> m_map;				/* +0x0C */
	paf::thread::Mutex m_mutex;					/* +0x18 */
};

/* results of an avatar panel image set as a widget's draw object */
void onAvatarLoadedBalloon(int32_t eventId, paf::ui::Handler *handler, paf::ui::Event *event,
			   void *userData);
void onAvatarLoadedNormal(int32_t eventId, paf::ui::Handler *handler, paf::ui::Event *event,
			  void *userData);
void onAvatarFailed(int32_t eventId, paf::ui::Handler *handler, paf::ui::Event *event,
		    void *userData);

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_ADDRESS_MAP_H */
