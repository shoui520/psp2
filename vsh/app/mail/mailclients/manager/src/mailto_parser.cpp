/*
 * MailtoParser implementation (0x81036CC4..0x810376F8).
 */
#include <sceerror.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/list>
#include <common/string_util.h>
#include <http/http.h>
#include "manager/include/mailto_parser.h"

using namespace paf;
using namespace paf::common;

namespace mail {

struct NameIdEntry {
	int32_t id;
	const char *name;
};

static const char *s_cmdSend = "send";
static const char *s_cmdChatView = "chatview";
static const char *s_cmdRecipientList = "recipientlist";
static const char *s_cmdView = "view";
static const char *s_cmdLaunch = "launch";

static const char *s_paramFile = "file";
static const char *s_paramTo = "to";
static const char *s_paramCc = "cc";
static const char *s_paramBcc = "bcc";
static const char *s_paramSubject = "subject";
static const char *s_paramBody = "body";
static const char *s_paramAttach = "attach";
static const char *s_paramDelete = "delete";
static const char *s_paramGid = "gid";
static const char *s_paramUid = "uid";
static const char *s_paramMode = "mode";

MailtoParser::MailtoParser()
	: m_scheme(SCHEME_NONE)
	, m_command(CMD_NONE)
	, m_addresses()
	, m_params()
{
}

MailtoParser::~MailtoParser()
{
}

intrusive_ptr<Address> MailtoParser::CreateAddress(int32_t scheme, const string &onlineId)
{
	if (scheme > 0 && scheme <= SCHEME_GRPMSG) {
		intrusive_ptr<Address> addr(new Address());
		if (addr.get() != NULL) {
			addr->m_onlineId = onlineId;
			return addr;
		}
	}
	return intrusive_ptr<Address>(NULL);
}

int32_t MailtoParser::HandleParam(int32_t scheme, int32_t command, int32_t key,
				  const string &value)
{
	(void)command;
	int32_t ret = 0;

	switch (key) {
	case PARAM_TO:
	case PARAM_CC:
	case PARAM_BCC: {
		list<string> tokens;
		string_util::tokenize(tokens, value, 0, ',');
		for (list<string>::iterator it = tokens.begin(); it != tokens.end(); ++it) {
			intrusive_ptr<Address> addr = CreateAddress(scheme, *it);
			if (addr.get() != NULL)
				m_addresses[key].push_back(addr);
		}
		break;
	}
	case PARAM_SUBJECT: {
		string decoded = http::url::Decode(value.c_str());
		m_params[PARAM_SUBJECT] = decoded;
		break;
	}
	case PARAM_BODY: {
		string decoded = http::url::Decode(value.c_str());
		m_params[PARAM_BODY] = decoded;
		break;
	}
	case PARAM_ATTACH:
		ret = ValidateAttachFile(value);
		if (ret == 0)
			m_params[PARAM_ATTACH] = value;
		break;
	case PARAM_DELETE:
		m_params[PARAM_DELETE] = value;
		break;
	case PARAM_GID:
		m_params[PARAM_GID] = value;
		break;
	case PARAM_UID:
		m_params[PARAM_UID] = value;
		break;
	case PARAM_MODE:
		m_params[PARAM_MODE] = value;
		break;
	default:
		break;
	}

	return ret;
}

int32_t MailtoParser::ParseQuery(int32_t scheme, int32_t command,
				 const char *begin, const char *end, size_t *consumed)
{
	const char *p = begin;
	int32_t ret = 0;

	while (p < end && ret == 0) {
		const char *keyEnd = p;
		while (keyEnd < end &&
		       sce_paf_strchr("abcdefghijklmnopqrstuvwxyz", *keyEnd) != NULL) {
			++keyEnd;
		}
		size_t keyLen = (size_t)(keyEnd - p);
		if (p < keyEnd) {
			const char *keyStart = p;
			p = keyEnd;
			if (*keyEnd == '=') {
				p = keyEnd + 1;
				const char *valEnd = p;
				while (valEnd < end && *valEnd != '&')
					++valEnd;
				int32_t paramRet = 0;
				if (p < valEnd) {
					size_t valLen = (size_t)(valEnd - p);
					string val;
					val.assign(p, valLen);

					const NameIdEntry params[11] = {
						{ PARAM_FILE,    s_paramFile },
						{ PARAM_TO,      s_paramTo },
						{ PARAM_CC,      s_paramCc },
						{ PARAM_BCC,     s_paramBcc },
						{ PARAM_SUBJECT, s_paramSubject },
						{ PARAM_BODY,    s_paramBody },
						{ PARAM_ATTACH,  s_paramAttach },
						{ PARAM_DELETE,  s_paramDelete },
						{ PARAM_GID,     s_paramGid },
						{ PARAM_UID,     s_paramUid },
						{ PARAM_MODE,    s_paramMode }
					};

					for (size_t i = 0; i < 11 && paramRet == 0; ++i) {
						if (sce_paf_strlen(params[i].name) == keyLen &&
						    sce_paf_strncmp(keyStart, params[i].name, keyLen) == 0) {
							paramRet = HandleParam(scheme, command, params[i].id, val);
							break;
						}
					}
					p += valLen;
					ret = paramRet;
				}
				if (*p != '&')
					continue;
				++p;
			} else {
				ret = SCE_ERROR_ERRNO_EINVAL;
			}
		} else {
			ret = SCE_ERROR_ERRNO_EINVAL;
		}
	}

	*consumed = (size_t)(p - begin);
	return ret;
}

int32_t MailtoParser::ParseCommand(int32_t scheme, const char *begin, const char *end)
{
	int32_t ret = 0;
	if (begin < end) {
		const char *p = begin;
		while (p < end &&
		       sce_paf_strchr("abcdefghijklmnopqrstuvwxyz", *p) != NULL) {
			++p;
		}
		size_t cmdLen = (size_t)(p - begin);
		if (begin < p) {
			const char *next = p;
			if (p == end || *p == '?') {
				if (p < end)
					next = p + 1;

				const NameIdEntry cmds[5] = {
					{ CMD_SEND,          s_cmdSend },
					{ CMD_CHATVIEW,      s_cmdChatView },
					{ CMD_RECIPIENTLIST, s_cmdRecipientList },
					{ CMD_VIEW,          s_cmdView },
					{ CMD_LAUNCH,        s_cmdLaunch }
				};

				for (size_t i = 0; i < 5; ++i) {
					if (sce_paf_strlen(cmds[i].name) == cmdLen &&
					    sce_paf_strncmp(begin, cmds[i].name, cmdLen) == 0) {
						m_command = cmds[i].id;
						if (next < end) {
							size_t consumed = 0;
							ret = ParseQuery(scheme, cmds[i].id, next, end, &consumed);
						}
						break;
					}
				}
			} else {
				ret = SCE_ERROR_ERRNO_EINVAL;
			}
		} else {
			ret = SCE_ERROR_ERRNO_EINVAL;
		}
	}
	return ret;
}

int32_t MailtoParser::Parse(const string &uri)
{
	int32_t ret = 0;
	const char *begin = uri.c_str();
	const char *end = begin + uri.size();

	while (begin < end) {
		char c = *(end - 1);
		if (c != '\r' && c != '\n' && c != '\t')
			break;
		--end;
	}

	if (begin >= end)
		return SCE_ERROR_ERRNO_EINVAL;

	const char *p = begin;
	while (p < end &&
	       sce_paf_strchr("abcdefghijklmnopqrstuvwxyz", *p) != NULL) {
		++p;
	}

	if (begin >= p)
		return SCE_ERROR_ERRNO_EINVAL;

	if (*p != ':')
		return SCE_ERROR_ERRNO_EINVAL;

	const NameIdEntry schemes[2] = {
		{ SCHEME_PSNMSG, "psnmsg:" },
		{ SCHEME_GRPMSG, "grpmsg:" }
	};

	const char *next = p + 1;
	size_t schemeLen = (size_t)(p - begin + 1);
	for (size_t i = 0; i < 2; ++i) {
		if (sce_paf_strlen(schemes[i].name) == schemeLen &&
		    sce_paf_strncmp(begin, schemes[i].name, schemeLen) == 0) {
			m_scheme = schemes[i].id;
			ret = ParseCommand(schemes[i].id, next, end);
			break;
		}
	}

	return ret;
}

void MailtoParser::GetAddresses(int32_t key, vector<intrusive_ptr<Address> > &out)
{
	map<int32_t, vector<intrusive_ptr<Address> > >::iterator it = m_addresses.find(key);
	if (it != m_addresses.end()) {
		vector<intrusive_ptr<Address> > copy(it->second);
		out.swap(copy);
	}
}

const string &MailtoParser::GetParam(int32_t key)
{
	map<int32_t, string>::iterator it = m_params.find(key);

	if (it != m_params.end())
		return it->second;

	static string s_empty;
	return s_empty;
}

bool MailtoParser::IsSupported() const
{
	struct Entry {
		int32_t scheme;
		int32_t command;
	};
	const Entry entries[6] = {
		{ SCHEME_PSNMSG, CMD_SEND },
		{ SCHEME_PSNMSG, CMD_CHATVIEW },
		{ SCHEME_PSNMSG, CMD_RECIPIENTLIST },
		{ SCHEME_PSNMSG, CMD_VIEW },
		{ SCHEME_PSNMSG, CMD_LAUNCH },
		{ SCHEME_GRPMSG, CMD_SEND }
	};

	for (size_t i = 0; i < 6; ++i) {
		if (entries[i].scheme == m_scheme && entries[i].command == m_command)
			return true;
	}
	return false;
}

} /* namespace mail */
