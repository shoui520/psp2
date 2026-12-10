/*
 * SceNpMessageContacts's exports (vs0:sys/external/np_message_contacts.suprx) that the
 * invitation dialog calls: contacts_list_plugin's module functions, and the contacts database's
 * open and close. The module is the contacts_list_plugin (fl_dlg) of the friend list dialog;
 * each export is one of its functions (exports.yml binds them):
 *   0212231C, 812F9D28, 92636117, 88E9872C  fl_dlg::ContactsListPlugin{Init,Start,Stop,Exit}
 *   0E98ECFC                                fl_dlg::ContactsListPluginSetParam
 *   017D299D, 21B462D1                      fl_dlg::{Init,Term}FriendsDcnClient
 *   3E7B69AE, C157920F                      fl_dlg::{Open,Close}FriendsStorageDb
 *   E5E42852, 44B59B98                      fl_dlg::{Init,Term}FriendsSystem
 *   2117B92A                                fl_dlg::RefreshAccountSignedIn
 *   FA2CA5A5                                fl_dlg::AppPluginOnExit
 *   925DC293, B88EDD4E, 5BDDA402            fl_dlg::{Init,Term}ImpsPresence, UnregisterImpsObserver
 * The importers call them by their NID names.
 */
#ifndef NP_MESSAGE_CONTACTS_H
#define NP_MESSAGE_CONTACTS_H

#include <scetypes.h>

namespace paf {
class Plugin;
}

extern "C" {

/* contacts_list_plugin's init, start, stop and exit functions */
void SceNpMessageContacts_0212231C(paf::Plugin *plugin);
void SceNpMessageContacts_812F9D28(paf::Plugin *plugin);
void SceNpMessageContacts_92636117(paf::Plugin *plugin);
void SceNpMessageContacts_88E9872C(paf::Plugin *plugin);

/* the contacts database: opened from the friends database's path, in four steps */
int SceNpMessageContacts_017D299D(void);
int SceNpMessageContacts_3E7B69AE(const char *path);
int SceNpMessageContacts_E5E42852(void);
int SceNpMessageContacts_2117B92A(void);

/* and closed, in four steps */
int SceNpMessageContacts_FA2CA5A5(void);
int SceNpMessageContacts_44B59B98(void);
int SceNpMessageContacts_C157920F(void);
int SceNpMessageContacts_21B462D1(void);

}

#endif
