/*
 * MailtoParser: psnmsg: / grpmsg: launch URI parser (0x81036CC4..0x810376F8).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_MAILTO_PARSER_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_MAILTO_PARSER_H

#include <stdint.h>
#include <std/string>
#include <std/vector>
#include <std/map>
#include <std/memory>
#include "common/include/mail_types.h"

namespace mail {

class MailtoParser {
public:
	enum Scheme {
		SCHEME_NONE   = 0,
		SCHEME_PSNMSG = 1,
		SCHEME_GRPMSG = 2
	};

	enum Command {
		CMD_NONE          = 0,
		CMD_SEND          = 1,
		CMD_CHATVIEW      = 2,
		CMD_RECIPIENTLIST = 3,
		CMD_VIEW          = 4,
		CMD_LAUNCH        = 5
	};

	enum ParamKey {
		PARAM_FILE    = 1,
		PARAM_TO      = 2,
		PARAM_CC      = 3,
		PARAM_BCC     = 4,
		PARAM_SUBJECT = 5,
		PARAM_BODY    = 6,
		PARAM_ATTACH  = 7,
		PARAM_DELETE  = 8,
		PARAM_GID     = 9,
		PARAM_UID     = 10,
		PARAM_MODE    = 11
	};

	MailtoParser();
	~MailtoParser();

	int32_t Parse(const paf::string &uri);
	/* whether the scheme takes the command */
	bool IsSupported() const;
	/* the parameter's value, or an empty string */
	const paf::string &GetParam(int32_t key);
	void GetAddresses(int32_t key,
			  paf::vector<paf::intrusive_ptr<Address> > &out);

	int32_t m_scheme;								/* +0x00 */
	int32_t m_command;								/* +0x04 */
	paf::map<int32_t, paf::vector<paf::intrusive_ptr<Address> > > m_addresses;	/* +0x08 */
	paf::map<int32_t, paf::string> m_params;					/* +0x14 */

private:
	paf::intrusive_ptr<Address> CreateAddress(int32_t scheme,
						  const paf::string &onlineId);
	int32_t HandleParam(int32_t scheme, int32_t command, int32_t key,
			    const paf::string &value);
	int32_t ParseQuery(int32_t scheme, int32_t command,
			   const char *begin, const char *end, size_t *consumed);
	int32_t ParseCommand(int32_t scheme, const char *begin, const char *end);
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_MAILTO_PARSER_H */
