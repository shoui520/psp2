#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

extern int sceClibPrintf(const char *fmt, ...);
extern int sceClibVprintf(const char *fmt, va_list args);

struct AvUtilListNode {
	struct AvUtilListNode *m_prev;
	void *m_value;
	struct AvUtilListNode *m_next;
};

/* 0x8115e674 */
int avPlayerLogInfo(int level, const char *fn, int line, const char *fmt, ...)
{
	va_list va;
	va_start(va, fmt);
	if (level == 3) {
		sceClibPrintf("D/ %s [%d]: ", fn, line);
		sceClibVprintf(fmt, va);
		line = sceClibPrintf("\n");
	}
	va_end(va);
	return line;
}

/* 0x8115e6cc */
int avPlayerLogError(int level, const char *fn, int line, const char *fmt, ...)
{
	va_list va;
	va_start(va, fmt);
	if (level == 2 || level == 3) {
		sceClibPrintf("E/ %s [%d]: ", fn, line);
		sceClibVprintf(fmt, va);
		line = sceClibPrintf("\n");
	}
	va_end(va);
	return line;
}

/* 0x8115e728 */
int avPlayerLogDebug(int level, const char *fn, int line, const char *fmt, ...)
{
	va_list va;
	va_start(va, fmt);
	if (level == 1 || level == 3) {
		sceClibVprintf(fmt, va);
		level = sceClibPrintf("\n");
	}
	va_end(va);
	return level;
}

/* 0x8115e774 */
void *avPlayerListNodeAtDemux(void *nodePtr, int curIdx, int targetIdx)
{
	struct AvUtilListNode *node = (struct AvUtilListNode *)nodePtr;
	if (curIdx == targetIdx)
		return &node->m_value;
	return avPlayerListNodeAtDemux(node->m_next, curIdx + 1, targetIdx);
}

/* 0x8115e798 */
int avPlayerLogWarn(int level, const char *fn, int line, const char *fmt, ...)
{
	va_list va;
	va_start(va, fmt);
	if (level == 2 || level == 3) {
		sceClibPrintf("W/ %s [%d]: ", fn, line);
		sceClibVprintf(fmt, va);
		line = sceClibPrintf("\n");
	}
	va_end(va);
	return line;
}

/* 0x8115e7f4 */
void *avPlayerListNodePrevDemux(void *nodePtr, void *target)
{
	struct AvUtilListNode *node = (struct AvUtilListNode *)nodePtr;
	if (target == node)
		return node->m_prev;
	return avPlayerListNodePrevDemux(node->m_next, target);
}

/* 0x8115e814 */
void *avPlayerListNodeAtSrc(void *nodePtr, int curIdx, int targetIdx)
{
	struct AvUtilListNode *node = (struct AvUtilListNode *)nodePtr;
	if (curIdx == targetIdx)
		return &node->m_value;
	return avPlayerListNodeAtSrc(node->m_next, curIdx + 1, targetIdx);
}

/* 0x8115e838 */
void *avPlayerListNodeAtStream(void *nodePtr, int curIdx, int targetIdx)
{
	struct AvUtilListNode *node = (struct AvUtilListNode *)nodePtr;
	if (curIdx == targetIdx)
		return &node->m_value;
	return avPlayerListNodeAtStream(node->m_next, curIdx + 1, targetIdx);
}

/* 0x8115e85c */
void *avPlayerListNodePrevStream(void *nodePtr, void *target)
{
	struct AvUtilListNode *node = (struct AvUtilListNode *)nodePtr;
	if (target == node)
		return node->m_prev;
	return avPlayerListNodePrevStream(node->m_next, target);
}

/* 0x8115e87c */
void *avPlayerListNodeAtTrack(void *nodePtr, int curIdx, int targetIdx)
{
	struct AvUtilListNode *node = (struct AvUtilListNode *)nodePtr;
	if (curIdx == targetIdx)
		return &node->m_value;
	return avPlayerListNodeAtTrack(node->m_next, curIdx + 1, targetIdx);
}

/* 0x8115e8a0 */
void *avPlayerListNodePrevTrack(void *nodePtr, void *target)
{
	struct AvUtilListNode *node = (struct AvUtilListNode *)nodePtr;
	if (target == node)
		return node->m_prev;
	return avPlayerListNodePrevTrack(node->m_next, target);
}

/* 0x8115e9b8 */
void *avPlayerListNodeAtAu(void *nodePtr, int curIdx, int targetIdx)
{
	struct AvUtilListNode *node = (struct AvUtilListNode *)nodePtr;
	if (curIdx == targetIdx)
		return &node->m_value;
	return avPlayerListNodeAtAu(node->m_next, curIdx + 1, targetIdx);
}

/* 0x8115e9dc */
void *avPlayerListNodePrevAu(void *nodePtr, void *target)
{
	struct AvUtilListNode *node = (struct AvUtilListNode *)nodePtr;
	if (target == &node->m_value)
		return node;
	void *res = avPlayerListNodePrevAu(node->m_next, target);
	if (res == node->m_next) {
		node->m_next = NULL;
		return NULL;
	}
	return res;
}

/* 0x8115ea04 */
void *avPlayerListNodeAtOut(void *nodePtr, int curIdx, int targetIdx)
{
	struct AvUtilListNode *node = (struct AvUtilListNode *)nodePtr;
	if (curIdx == targetIdx)
		return &node->m_value;
	return avPlayerListNodeAtOut(node->m_next, curIdx + 1, targetIdx);
}

/* 0x8115ea28 */
void *avPlayerListNodePrevOut(void *nodePtr, void *target)
{
	struct AvUtilListNode *node = (struct AvUtilListNode *)nodePtr;
	if (target == &node->m_value)
		return node;
	void *res = avPlayerListNodePrevOut(node->m_next, target);
	if (res == node->m_next) {
		node->m_next = NULL;
		return NULL;
	}
	return res;
}
