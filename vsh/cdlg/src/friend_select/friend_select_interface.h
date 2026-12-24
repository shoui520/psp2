/*
 * The interface friend_select_plugin publishes with Plugin::SetInterface(1, ...).
 */
#ifndef SYS_USERMODE_FRIEND_SELECT_INTERFACE_H
#define SYS_USERMODE_FRIEND_SELECT_INTERFACE_H

#include <stdint.h>
#include <np/np_common.h>
#include <plugin.h>
#include <std/list>

struct FriendSelectInterface {
	void (*abort)(void);
};

/* Multi-select external parameter passed via Plugin::GetArg("multi_data") */
struct FriendSelectMultiExternalParam {
	uint32_t maxTotal;
	paf::list<SceNpId> existingList;
	paf::list<SceNpId> selectedList;
};

/* the plugin's module functions */
void FriendSelectSetParam(paf::Plugin::InitParam2 *param);
void FriendSelectInit(paf::Plugin *plugin);
void FriendSelectStart(paf::Plugin *plugin);
void FriendSelectStop(paf::Plugin *plugin);
void FriendSelectExit(paf::Plugin *plugin);

#endif /* SYS_USERMODE_FRIEND_SELECT_INTERFACE_H */
