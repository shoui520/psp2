/*
 * np_push_ctl_cmd.cpp
 * Control command queue and worker thread for np_push_vsh.
 */
#include "../np_push_internal.h"

namespace sce {
namespace Np {
namespace Push {

static const char *const kNpPushCtlCmdFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_ctl_cmd.cpp";

struct CtlCmd {
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	virtual ~CtlCmd() {}
	int eventId;
	int code;
	int retrySec;
	int status;
	int type;

	CtlCmd();
	explicit CtlCmd(int cmdType);
};

CtlCmd::CtlCmd()
{
	type = -1;
}

CtlCmd::CtlCmd(int cmdType)
{
	type = cmdType;
}

struct CtlCmdQueue {
	void **vtable;
	unsigned char base[0x4C];

	CtlCmdQueue();
	~CtlCmdQueue();
	int Init(void);
	int Wakeup(void);
	int Push(const CtlCmd *cmd, int timeout);
	int Pop(CtlCmd *outCmd, int timeout);
	int Drain(CtlCmd *outCmd);
};

/* Base EventQueue vtable is provided by SceNpCommonPs4_7E37A6BF / 3311DD67 */
class CtlCmdQueueImpl {
public:
	CtlCmdQueueImpl();
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	virtual ~CtlCmdQueueImpl();
	int Init(void);
	int Wakeup(void);
	int Push(const CtlCmd *cmd, int timeout);
	int Pop(CtlCmd *outCmd, int timeout);
	int Drain(CtlCmd *outCmd);
private:
	unsigned char m_eventQueue[0x4C];
};

CtlCmdQueueImpl::CtlCmdQueueImpl()
{
	SceNpCommonPs4_7E37A6BF(this, GetAllocatorWithError());
}

CtlCmdQueueImpl::~CtlCmdQueueImpl()
{
	if (!SceNpCommonPs4_DC7BB7F1(this)) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"~CtlCmdQueue", kNpPushCtlCmdFile, 94,
			"ASSERT", "EventQueue::IsEmpty()"));
	}
	SceNpCommonPs4_3311DD67(this);
}

int CtlCmdQueueImpl::Init(void)
{
	int ret = SceNpCommonPs4_EDE54448(this, "SceNpPushCtlCmdQueue", 24, 64);
	return (ret >= 0) ? 0 : ret;
}

int CtlCmdQueueImpl::Wakeup(void)
{
	int ret = SceNpCommonPs4_3A4163FD(this, (void *)3);
	return (ret >= 0) ? 0 : ret;
}

int CtlCmdQueueImpl::Push(const CtlCmd *cmd, int timeout)
{
	int ret = SceNpCommonPs4_38E19C68(this, (void *)cmd, 24, timeout);
	return (ret >= 0) ? 0 : ret;
}

int CtlCmdQueueImpl::Pop(CtlCmd *outCmd, int timeout)
{
	int ret = SceNpCommonPs4_F634B111(this, outCmd, 24, timeout);
	return (ret >= 0) ? 0 : ret;
}

int CtlCmdQueueImpl::Drain(CtlCmd *outCmd)
{
	CtlCmd *outArr[1];
	outArr[0] = outCmd;
	int ret = SceNpCommonPs4_6C3B5D0F(this, outArr, 24);
	return (ret >= 0) ? 0 : ret;
}

struct ThreadParam {
	const char *name;
	SceSize stackSize;
	SceUInt32 attribute;
	int priority;
};

int CtlRunLoop(Ctl *ctl);

class CtlThread {
public:
	explicit CtlThread(Ctl *ctl);
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	virtual ~CtlThread();
	virtual int Run(void);
	int Init(void);
private:
	unsigned char m_thread[0x38];
	Ctl *m_ctl;
};

CtlThread::CtlThread(Ctl *ctl)
{
	SceNpCommonPs4_04CBEB81(this);
	m_ctl = ctl;
}

CtlThread::~CtlThread()
{
	SceNpCommonPs4_502309F4(this);
}

int CtlThread::Init(void)
{
	ThreadParam param;
	param.name = "SceNpPushCtl";
	param.stackSize = 0x2000;
	param.attribute = 0x10000100u;
	param.priority = 0;
	return SceNpCommonPs4_C8F1844F(this, &param);
}

int CtlThread::Run(void)
{
	CtlRunLoop(m_ctl);
	return 0;
}

CtlCmdQueueImpl *CtlCmdQueueCreate(void *raw)
{
	return new (raw) CtlCmdQueueImpl();
}

void CtlCmdQueueDestroy(CtlCmdQueueImpl *queue)
{
	delete queue;
}

int CtlCmdQueueInit(CtlCmdQueueImpl *queue)
{
	return queue->Init();
}

int CtlCmdQueueWakeup(CtlCmdQueueImpl *queue)
{
	return queue->Wakeup();
}

int CtlCmdQueuePush(CtlCmdQueueImpl *queue, const CtlCmd *cmd, int timeout)
{
	return queue->Push(cmd, timeout);
}

int CtlCmdQueuePop(CtlCmdQueueImpl *queue, CtlCmd *outCmd, int timeout)
{
	return queue->Pop(outCmd, timeout);
}

int CtlCmdQueueDrain(CtlCmdQueueImpl *queue, CtlCmd *outCmd)
{
	return queue->Drain(outCmd);
}

CtlThread *CtlThreadCreate(void *raw, Ctl *ctl)
{
	return new (raw) CtlThread(ctl);
}

void CtlThreadDestroy(CtlThread *thread)
{
	delete thread;
}

int CtlThreadInit(CtlThread *thread)
{
	return thread->Init();
}

void CtlThreadJoin(CtlThread *thread)
{
	SceNpCommonPs4_2C0585AD(thread, NULL);
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
