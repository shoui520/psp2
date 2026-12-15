#include "second_screen.h"
#include <std/string.h>
#include <kernel/sysmem.h>

extern "C" {
int sceGxmMapMemory(void *base, SceSize size, uint32_t attr);
int sceGxmUnmapMemory(void *base);
}

#define SCE_GXM_MEMORY_ATTRIB_READ 1

using paf::Url;
using paf::string;
using paf::ui::WebView;
using paf::job::JobItem;
using paf::job::JobQueue;
using paf::common::SharedPtr;

string BuildErrorJs(const string &callback, int errCode)
{
	string js = string("javascript:") + callback + "('error:";
	const char *msg;
	switch (errCode) {
	case 2:
		msg = "user canceled";
		break;
	case 3:
		msg = "busy";
		break;
	case 4:
		msg = "exceeded";
		break;
	case 5:
		msg = "unknown format";
		break;
	default:
		msg = "unknown";
		break;
	}
	return js + msg + "');";
}

int SendErrorJs(WebView *view, const string &callback, int errCode)
{
	string js = BuildErrorJs(callback, errCode);
	return view->LoadUrl(Url(js));
}

string BuildBoolJs(const string &callback, bool value)
{
	const char *val = value ? "'TRUE'" : "'FALSE'";
	return string("javascript:") + callback + "(" + val + ");";
}

int SendBoolJs(WebView *view, const string &callback, bool value)
{
	string js = BuildBoolJs(callback, value);
	return view->LoadUrl(Url(js));
}

SharedPtr<JobItem> EnqueueWebBridgeJob(JobItem *item)
{
	SharedPtr<JobItem> sp(item);
	if (sp.get() != NULL) {
		if (JobQueue::default_queue->Enqueue(sp) < 0)
			sp.reset();
	}
	return sp;
}

WebBridgeJobItem::WebBridgeJobItem(const char *name, FinishCallback cb, void *userdata)
	: JobItem(name, NULL), m_finishCallback(cb), m_userdata(userdata)
{
}

WebBridgeJobItem::~WebBridgeJobItem()
{
}

void WebBridgeJobItem::Finish(int result)
{
	void *ud = m_userdata;
	FinishCallback cb = m_finishCallback;
	m_userdata = NULL;
	m_finishCallback = NULL;
	cb(this, ud, result);
}

WebBridgeMemBlock::WebBridgeMemBlock(const char *name, int type, size_t size)
	: m_type(type), m_uid(0), m_base(NULL), m_size(0)
{
	SceKernelMemBlockType memType = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW;
	size_t align = 0x1000;
	if (type == 2) {
		memType = SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW;
		align = 0x100000;
	}
	size_t alignedSize = ((size + align - 1) / align) * align;
	SceUID uid = sceKernelAllocMemBlock(name, memType, alignedSize, NULL);
	if (uid < 0)
		return;
	m_uid = uid;
	void *base = NULL;
	if (sceKernelGetMemBlockBase(uid, &base) < 0)
		return;
	m_base = base;
	if (type == 2 && sceGxmMapMemory(base, alignedSize, SCE_GXM_MEMORY_ATTRIB_READ) != 0)
		return;
	m_size = size;
	m_name = name;
}

WebBridgeMemBlock *WebBridgeMemBlock::Create(const char *name, int type, size_t size)
{
	WebBridgeMemBlock *block = new WebBridgeMemBlock(name, type, size);
	if (block == NULL)
		return NULL;
	if (block->m_uid != 0 && block->m_base != NULL && block->m_size != 0)
		return block;
	if (block->m_size != 0 && block->m_type == 2)
		sceGxmUnmapMemory(block->m_base);
	if (block->m_uid != 0)
		sceKernelFreeMemBlock(block->m_uid);
	delete block;
	return NULL;
}

void WebBridgeMemBlock::Destroy(WebBridgeMemBlock *block)
{
	if (block == NULL)
		return;
	if (block->m_size != 0 && block->m_type == 2)
		sceGxmUnmapMemory(block->m_base);
	if (block->m_uid != 0)
		sceKernelFreeMemBlock(block->m_uid);
	delete block;
}

WebBridgeTask::WebBridgeTask(WebBridge *bridge, WebView *view)
	: m_bridge(bridge), m_view(view)
{
}

WebBridgeTask::~WebBridgeTask()
{
	m_view = NULL;
	m_bridge = NULL;
}

void WebBridgeTask::Cancel(bool)
{
	m_view = NULL;
}

bool WebBridgeTask::IsCanceled() const
{
	return m_view == NULL;
}

void WebBridgeTask::Finish(bool isInit)
{
	m_bridge->FinishTask(isInit);
}

int WebBridgeTask::SendError(WebView *view, const string &callback, int errCode)
{
	if (errCode < 0)
		errCode = 6;
	return SendErrorJs(view, callback, errCode);
}

CommonDialogBase::~CommonDialogBase()
{
}

WebBridgeDialogTask::~WebBridgeDialogTask()
{
	if (m_dialog != NULL)
		delete m_dialog;
	m_dialog = NULL;
}
