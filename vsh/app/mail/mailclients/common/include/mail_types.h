/*
 * Shared types, error codes, and forward declarations for ScePsnMail
 * (vs0:app/NPXS10014/eboot.bin).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_COMMON_MAIL_TYPES_H
#define VSH_APP_MAIL_MAILCLIENTS_COMMON_MAIL_TYPES_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common/ref_obj.h>
#include <std/memory>
#include <std/string>
#include <std/vector>
#include <std/list>
#include <std/map>
#include <plugin.h>
#include <np/np_common.h>

struct NpLookupPanel;

namespace mail {

/* ScePsnMail internal error codes (0x80106E00..0x80106EFF), after the messages shown for them */
enum {
	MAIL_ERROR_GENERIC                 = 0x80106E01u,
	MAIL_ERROR_PENDING                 = 0x80106E11u,
	MAIL_ERROR_ABORTED                 = 0x80106E12u,
	MAIL_ERROR_NO_EXPIRE               = 0x80106E13u,
	MAIL_ERROR_FILE_DELETED            = 0x80106E21u,
	MAIL_ERROR_DELETE_SOME             = 0x80106E22u,
	MAIL_ERROR_FILE_SIZE_OVER          = 0x80106E23u,
	MAIL_ERROR_UNSUPPORTED_FILE        = 0x80106E24u,
	MAIL_ERROR_INVALID_FILE            = 0x80106E25u,
	MAIL_ERROR_PLAY_IMAGE              = 0x80106E26u,
	MAIL_ERROR_SAVE_IMAGE              = 0x80106E27u,
	MAIL_ERROR_DELETE_MESSAGE          = 0x80106E28u,
	MAIL_ERROR_NO_MEMORY_CARD          = 0x80106E29u,
	MAIL_ERROR_NOT_FOUND               = 0x80106E31u,
	MAIL_ERROR_NET_DISCONNECTED        = 0x80106E32u,
	MAIL_ERROR_SEND_MESSAGE            = 0x80106E33u,
	MAIL_ERROR_NO_PARTY                = 0x80106E34u,
	MAIL_ERROR_CHAT_RESTRICTED         = 0x80106E35u,
	MAIL_ERROR_SIGNIN_REQUIRED         = 0x80106E41u,
	MAIL_ERROR_INVALID_ONLINE_ID       = 0x80106E42u,
	MAIL_ERROR_TOO_MANY_MEMBERS        = 0x80106E44u,
	MAIL_ERROR_WRONG_ONLINE_ID         = 0x80106E45u,
	MAIL_ERROR_NO_MESSAGE              = 0x80106E46u,
	MAIL_ERROR_ADD_RECIPIENTS          = 0x80106E47u,
	MAIL_ERROR_BLOCKED_USER            = 0x80106E48u,
	MAIL_ERROR_CHANGE_TITLE            = 0x80106E49u,
	MAIL_ERROR_NO_MICROPHONE           = 0x80106E50u,
	MAIL_ERROR_MICROPHONE_MUTED        = 0x80106E51u,
	MAIL_ERROR_MICROPHONE_DISABLED     = 0x80106E52u,
	MAIL_ERROR_VOICE_RECORD_UNAVAILABLE= 0x80106E53u,
	MAIL_ERROR_VOICE_PLAY_UNAVAILABLE  = 0x80106E54u,
	MAIL_ERROR_JOIN_SESSION            = 0x80106E55u,
	MAIL_ERROR_NO_SESSION              = 0x80106E56u,
	MAIL_ERROR_INIT_FAILED             = 0x80106EF1u,
	MAIL_ERROR_OUT_OF_MEMORY           = 0x80106EF2u,
	MAIL_ERROR_ACCOUNT_INFO        = 0x80106EF3u,
	MAIL_ERROR_DB_CORRUPT              = 0x80106EF4u,
	MAIL_ERROR_INTERNAL                = 0x80106EF5u
};

/*
 * PSN WebAPI server result for a session that no longer exists: the friend
 * profile shows "The game session or the party has ended." for it, and the
 * mail app turns it into MAIL_ERROR_NO_SESSION.
 */
static const int32_t NP_WEBAPI_SERVER_ERROR_SESSION_ENDED = (int32_t)0x8220400Du;

class MailPlugin;
class PsnMailPlugin;
class MailEvent;
class MailEventObserver;
class MailEventManager;
class Address;
class AddressMap;

/* Singleton accessor (0x81000448) */
PsnMailPlugin *GetPsnMailPlugin();

/* Validate an attachment file path (0x810582c6) */
int32_t ValidateAttachFile(const paf::string &path);

class GroupInfo;

/* Address object (84 bytes, RefObj, vtable 0x8113EB2C) */
class Address : public paf::common::RefObj {
public:
	enum Platform {
		PLATFORM_VITA = 1,
		PLATFORM_PS4 = 2
	};

	Address();
	virtual ~Address();

	void SetNpId(const SceNpId *npId);
	bool IsOnlineIdEqualNpId() const;
	void SetColor(uint32_t color);
	void RefreshAvatar(bool connected);
	void SetAvatarWidget(paf::ui::Widget *widget,
			     paf::intrusive_ptr<GroupInfo> group);
	void LoadAvatarImage(paf::ui::Widget *widget);
	void UpdateProfile(const char *iconUrl, const NpLookupPanel *info,
			   bool isPlus);
	void SetPlatforms(uint32_t platforms);

	uint32_t m_reserved;		/* +0x08 */
	SceNpId m_npId;			/* +0x0C */
	paf::string m_onlineId;		/* +0x30 (12B) */
	int32_t m_avatarState;		/* +0x3C */
	uint32_t m_color;		/* +0x40 (0x989898FF) */
	bool m_isPlus;		/* +0x44 */
	int32_t m_avatarIconUrlId;	/* +0x48 (-1) */
	int32_t m_avatarPanelUrlId;		/* +0x4C (-1) */
	uint32_t m_platforms;		/* +0x50: those the player is on */
};

} /* namespace mail */

PAF_VECTOR_NOINLINE_PUSH_BACK(paf::intrusive_ptr<mail::Address>,
			      paf::allocator<paf::intrusive_ptr<mail::Address> >)

#endif /* VSH_APP_MAIL_MAILCLIENTS_COMMON_MAIL_TYPES_H */
