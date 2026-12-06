/*
 * npp2_friend_dtors.h: Inline STL destructors for SceFriendLib container types
 * that Sony inlined inside libcdlg_npprofile2 (0x8106c268/0x8106c2b0/0x81055b3c/
 * 0x810576b2) while compiling friend_lib_list.cpp / friend_lib_core.cpp with
 * -Xautoinlinesize=0.
 */
#ifndef VSH_CDLG_NPP2_FRIEND_DTORS_H
#define VSH_CDLG_NPP2_FRIEND_DTORS_H

#include <std/list>
#include <std/vector>
#include "friend_select/friend_select_internal.h"

struct ImageCacheEntry;

PAF_VECTOR_INLINE_DTOR(FriendUserProfile)
PAF_LIST_INLINE_DTOR(FriendListPageCache *)
PAF_LIST_INLINE_DTOR(ImageCacheEntry *)

inline __attribute__((always_inline)) PopupListViewConfig::~PopupListViewConfig()
{
}

#endif /* VSH_CDLG_NPP2_FRIEND_DTORS_H */
