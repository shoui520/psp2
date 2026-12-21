/*
 * musiccore_playlist_base.cpp: MusicCorePlaylistBase constructor
 * (3.650.011-CEX: 0x811F27A2 / 0x811F293C).
 */
#include <stddef.h>
#include <stdint.h>
#include "musiccore_playlists.h"

extern int64_t g_musicCoreBlacklist[60];
extern uint8_t g_musicCoreBlacklistInited;
extern int g_musicCorePlaylistNextId;

/* 0x811F27A2 / 0x811F293C */
MusicCorePlaylistBase::MusicCorePlaylistBase(MusicCoreRejList *rejList,
					     MusicCoreOrderListFactory *orderList)
	: m_rejList(rejList),
	  m_info(),
	  m_valid(0),
	  m_mutex("SceShellMusicCoreDbListLock", 0),
	  m_orderHandle(NULL),
	  m_orderExtra(0),
	  m_orderList(orderList),
	  m_playlistId(0)
{
	int id = g_musicCorePlaylistNextId;
	m_playlistId = id;
	int next = (id == 0x7FFFFFFF) ? 0 : id;
	g_musicCorePlaylistNextId = next + 1;
	if (g_musicCoreBlacklistInited == 0) {
		g_musicCoreBlacklistInited = 1;
		for (int i = 0; i < 10; ++i) {
			int64_t *row = &g_musicCoreBlacklist[i * 6];
			row[0] = -1;
			row[1] = -1;
			row[2] = -1;
			row[3] = -1;
			row[4] = -1;
			row[5] = -1;
		}
	}
}
