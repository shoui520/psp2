/*
 * np_push_session_cmd.cpp
 * Push session command queue and thread for SceShell np_push_vsh.
 *
 * Original path: vsh/app/common/src/np/np_push_vsh/core/np_push_session_cmd.cpp
 */
#include "../np_push_internal.h"

namespace sce {
namespace Np {
namespace Push {

static const char *const kSessionCmdSrcFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_session_cmd.cpp";

extern void *GetAllocator(void);

struct SessionThreadParam {
	const char *name;
	SceSize stackSize;
	int priority;
	int cpuAffinity;
};

class SessionCmdQueue {
public:
	SessionCmdQueue()
	{
		SceNpCommonPs4_7E37A6BF(this, GetAllocatorWithError());
	}

	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
	virtual ~SessionCmdQueue()
	{
		if (SceNpCommonPs4_DC7BB7F1(this) == 0) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"~SessionCmdQueue", kSessionCmdSrcFile, 84,
				"ASSERT", "EventQueue::IsEmpty()"));
		}
		SceNpCommonPs4_3311DD67(this);
	}

	int Init(void)
	{
		int ret = SceNpCommonPs4_EDE54448(this, "SceNpPushSessionCmdQueue", 12, 64);
		return (ret >= 0) ? 0 : ret;
	}

	int Push(void *cmd, int timeout)
	{
		int ret = SceNpCommonPs4_38E19C68(this, cmd, 12, timeout);
		return (ret >= 0) ? 0 : ret;
	}

	int Pop(void *outCmd, int timeout)
	{
		int ret = SceNpCommonPs4_F634B111(this, outCmd, 12, timeout);
		return (ret >= 0) ? 0 : ret;
	}

	int TryPop(void *outCmd)
	{
		int ret = SceNpCommonPs4_6C3B5D0F(this, outCmd, 12);
		return (ret >= 0) ? 0 : ret;
	}

	SceUInt8 m_storage[0x4C];
};

class SessionThread {
public:
	explicit SessionThread(Session *session)
	{
		SceNpCommonPs4_04CBEB81(this);
		m_session = session;
	}

	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
	virtual ~SessionThread()
	{
		SceNpCommonPs4_502309F4(this);
	}

	int Init(void)
	{
		SessionThreadParam param;
		param.name = "SceNpPushSession";
		param.stackSize = 0x4000;
		param.priority = 0x10000100;
		param.cpuAffinity = 0;
		return SceNpCommonPs4_C8F1844F(this, &param);
	}

	virtual int Run(void)
	{
		m_session->MainLoop();
		return 0;
	}

	SceUInt8 m_storage[0x38];
	Session *m_session;
};

void *SessionCmdInit(void *cmd)
{
	return new (cmd) SessionCmd();
}

void *SessionCmdInitType(void *cmd, int cmdType)
{
	return new (cmd) SessionCmd(cmdType);
}

void *SessionCmdQueueCreate(void *mem)
{
	return new (mem) SessionCmdQueue();
}

int SessionCmdQueueInit(void *queue)
{
	return static_cast<SessionCmdQueue *>(queue)->Init();
}

int SessionCmdQueuePush(void *queue, void *cmd, int timeout)
{
	return static_cast<SessionCmdQueue *>(queue)->Push(cmd, timeout);
}

int SessionCmdQueuePop(void *queue, void *outCmd, int timeout)
{
	return static_cast<SessionCmdQueue *>(queue)->Pop(outCmd, timeout);
}

void SessionCmdQueueAbort(void *queue)
{
	SceNpCommonPs4_3A4163FD(queue, (void *)3);
}

void *SessionThreadCreate(void *mem, void *session)
{
	return new (mem) SessionThread(static_cast<Session *>(session));
}

int SessionThreadInit(void *thread)
{
	return static_cast<SessionThread *>(thread)->Init();
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
