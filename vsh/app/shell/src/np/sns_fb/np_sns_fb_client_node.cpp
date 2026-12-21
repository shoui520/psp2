/*
 * np_sns_fb_client_node.cpp
 * Per-IPC-client handle list node for SceNpSnsFb server
 * (3.650.011-CEX: 0x813423AC..0x8134258F).
 */
#include "np_sns_fb_internal.h"

extern int npSnsFbDestroyContext(int ctxId);
extern int npSnsFbAbortRequest(int reqId);
extern int npSnsFbCancelContext(int ctxId);

namespace sce {
namespace Np {
namespace SnsFb {

struct SnsFbContextNode {
	virtual ~SnsFbContextNode() {}
	int ctxId;			/* +0x04 */
	SnsFbContextNode *next;		/* +0x08 */
	SnsFbContextNode *prev;		/* +0x0C */
};					/* sizeof == 0x10 */

typedef void (*SnsFbCleanupCb)(int ctxId);

class SnsFbClientNode : public SnsFbHeapObject {
public:
	SnsFbClientNode(int sessionId, int appId, SnsFbCleanupCb cleanupCb);
	virtual ~SnsFbClientNode();

	int AddContext(int ctxId);
	int RemoveContext(int ctxId);
	int CancelAllContexts(void);
	int DestroyAllContexts(void);
	void SetSuspended(void);
	void SetResumed(void);

	int m_sessionId;		/* +0x04 */
	int m_appId;			/* +0x08 */
	int m_param;			/* +0x0C */
	SnsFbContextNode m_ctxHead;	/* +0x10 (0x10 bytes) */
	int m_active;			/* +0x20 */
	SnsFbCleanupCb m_cleanupCb;	/* +0x24 */
	SnsFbClientNode *m_next;	/* +0x28 */
	SnsFbClientNode *m_prev;	/* +0x2C */
};					/* sizeof == 0x30 */

SnsFbClientNode::SnsFbClientNode(int sessionId, int appId, SnsFbCleanupCb cleanupCb)
	: m_sessionId(sessionId)
	, m_appId(appId)
	, m_param(0)
	, m_active(0)
	, m_cleanupCb(cleanupCb)
	, m_next(NULL)
	, m_prev(NULL)
{
	sceClibMemset(&m_ctxHead, 0, sizeof(m_ctxHead));
}

SnsFbClientNode::~SnsFbClientNode()
{
	SnsFbContextNode *cur = m_ctxHead.next;
	while (cur != NULL) {
		SnsFbContextNode *next = cur->next;
		delete cur;
		cur = next;
	}
	m_ctxHead.next = NULL;
}

int SnsFbClientNode::AddContext(int ctxId)
{
	SnsFbContextNode *cur = m_ctxHead.next;
	while (cur != NULL) {
		if (cur->ctxId == ctxId) {
			return NP_SNS_FB_ERROR_INTERNAL;
		}
		cur = cur->next;
	}
	SnsFbContextNode *node = new SnsFbContextNode();
	if (node == NULL) {
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	node->ctxId = ctxId;
	node->next = NULL;
	node->prev = NULL;
	SnsFbContextNode *tail = &m_ctxHead;
	while (tail->next != NULL) {
		tail = tail->next;
	}
	tail->next = node;
	node->next = NULL;
	node->prev = tail;
	return 0;
}

int SnsFbClientNode::RemoveContext(int ctxId)
{
	SnsFbContextNode *cur = m_ctxHead.next;
	while (cur != NULL) {
		if (cur->ctxId == ctxId) {
			break;
		}
		cur = cur->next;
	}
	if (cur == NULL) {
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	if (cur->prev != NULL) {
		cur->prev->next = cur->next;
	}
	if (cur->next != NULL) {
		cur->next->prev = cur->prev;
	}
	delete cur;
	return 0;
}

int SnsFbClientNode::CancelAllContexts(void)
{
	SnsFbContextNode *cur = m_ctxHead.next;
	while (cur != NULL) {
		if (m_cleanupCb != NULL) {
			m_cleanupCb(cur->ctxId);
			npSnsFbCancelContext(cur->ctxId);
		}
		cur = cur->next;
	}
	return 0;
}

int SnsFbClientNode::DestroyAllContexts(void)
{
	SnsFbContextNode *cur = m_ctxHead.next;
	while (cur != NULL) {
		if (m_cleanupCb != NULL) {
			m_cleanupCb(cur->ctxId);
			npSnsFbDestroyContext(cur->ctxId);
		}
		cur = cur->next;
	}
	return 0;
}

void SnsFbClientNode::SetSuspended(void)
{
	m_active = 0;
}

void SnsFbClientNode::SetResumed(void)
{
	m_active = 1;
}

} /* namespace SnsFb */
} /* namespace Np */
} /* namespace sce */
