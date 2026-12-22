/* A request to the message servers, by way of NP's Web API. */
#ifndef MAIL_MIDDLEWARE_WEB_API_REQUEST_H
#define MAIL_MIDDLEWARE_WEB_API_REQUEST_H

#include <scetypes.h>
#include <std/string>
#include "json_sax_parser.h"
#include "mw_buffer.h"
#include "mw_sync.h"
#include "mw_types.h"

namespace msgmw {

/* where a body is read from or written to */
class DataPort {
public:
	virtual ~DataPort() {}
	virtual int Read(void *buf, SceSize size) = 0;
	virtual int Write(const void *buf, SceSize size) = 0;
};

class WebApiRequest : public RefObj, public HeapObj, public DataPort {
public:
	enum ApiGroup {
		API_GROUP_MESSAGING		= 0,
		API_GROUP_GAME_CUSTOM_DATA	= 1,
		API_GROUP_SESSION_INVITATION	= 2
	};

	enum Method {
		METHOD_GET	= 0,
		METHOD_POST	= 1,
		METHOD_PUT	= 2,
		METHOD_DELETE	= 3
	};

	enum Direction {
		DIRECTION_SEND		= 0,
		DIRECTION_RECEIVE	= 1
	};

	/* how much of a body went over the network */
	struct Progress {
		Progress() : total(0), startTime(0), lastTime(0), chunk(0), done(0) {}

		SceUInt32 total;		/* +0x00 */
		SceUInt64 startTime;		/* +0x08 */
		SceUInt64 lastTime;		/* +0x10: when the chunk's transfer began */
		SceUInt32 chunk;		/* +0x18 */
		SceUInt32 done;			/* +0x1C */
	};

	WebApiRequest();
	virtual ~WebApiRequest();

	virtual SceInt64 GetId() const { return m_requestId; }
	virtual int GetApiGroup() const { return API_GROUP_MESSAGING; }
	virtual int GetMethod() const { return METHOD_GET; }
	virtual const char *GetPath() const { return m_path.c_str(); }
	virtual SceSize GetContentLength() { return 0; }
	virtual const char *GetContentType() const { return NULL; }
	virtual int Send();
	virtual int Receive();
	virtual int Read(void *buf, SceSize size);
	virtual int Write(const void *buf, SceSize size);
	/* whether there is anything to ask for */
	virtual bool IsNeeded() const { return true; }
	/* whether the path takes the user's language */
	virtual bool NeedsLanguage() const { return false; }

	int Abort();
	/* in percent; the transfer that runs counts by its rate, in bytes a second */
	SceUInt32 GetProgress(SceUInt32 rate, int direction);
	int Create(int context);
	int GetStatusCode(int *status);
	int GetResponseLength(SceUInt32 *length);
	int GetResponseType(paf::string *type);
	void SetPath(const char *fmt, ...);

protected:
	/* gives the response to the parser */
	int ParseResponse(JsonSaxParser *parser)
	{
		Buffer buffer(0x8000);
		char *data = (char *)buffer.m_data;
		SceSize size = buffer.m_size;
		int result;

		while ((result = Read(data, size)) > 0)
			parser->Parse(data, result);
		return result < 0 ? result : 0;
	}

public:
	bool m_aborted;				/* +0x10 */
	paf::string m_path;			/* +0x14 */
	SceInt64 m_requestId;			/* +0x20 */
	Mutex m_progressMutex;			/* +0x28 */
	Progress m_sendProgress;		/* +0x50 */
	Progress m_receiveProgress;		/* +0x70 */
};

}

#endif
