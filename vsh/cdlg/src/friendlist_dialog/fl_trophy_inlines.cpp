/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * Out-of-line nptrophy inline methods & heap allocator callbacks kept non-inlined
 * in Sony's libcdlg_friendlist build (0x810380d8, 0x810380e0, 0x81038224,
 * 0x8103824e, 0x81038592, 0x81044686, 0x810457fc, 0x81045a42, 0x8104630c).
 * Compiled with -Xinlinemaxsize=0 so header inline definitions emit out-of-line.
 */
#include <nptrophy_runtime.h>
#include <nptrophy_io.h>
#include <nptrophy_net.h>

/* 0x81038592 */
void TrophyCancelToken::Term()
{
	m_mutex.Term();
}

/* 0x810380e0: TrophyProgress trivial destructor entry */
void npTrophyProgressNoopTerm(TrophyProgress *progress)
{
	(void)progress;
}

/* 0x81038224: TrophyHeapAllocator alloc callback adapter */
void *npTrophyHeapAllocCb(SceSize size, void *userCtx)
{
	(void)userCtx;
	return npTrophyHeapAlloc(size);
}

/* 0x8103824e: TrophyHeapAllocator free callback adapter */
void npTrophyHeapFreeCb(void *ptr, void *userCtx)
{
	(void)userCtx;
	npTrophyHeapFree(ptr);
}

/* Unreferenced anchors (GC-stripped by --gc-sections) that force emission of
 * Sony's 5 out-of-line header-inline methods in this TU. */
int flTrophyEmitCtorInlines(const TrophyStatusInfo *status,
			    const TrophyHttpRequest *request)
{
	TrophyProgress progress;
	TrophyXmlAttrBuilder attrBuilder;
	TrophyXmlDocBuilder docBuilder;
	(void)progress;
	(void)attrBuilder;
	(void)docBuilder;
	return (status->IsValid() ? 1 : 0) | (request->IsOpen() ? 2 : 0);
}

int flTrophyEmitMethodInlines(const TrophyStatusInfo *status,
			      const TrophyHttpRequest *request)
{
	bool (TrophyStatusInfo::*isValidFn)() const = &TrophyStatusInfo::IsValid;
	bool (TrophyHttpRequest::*isOpenFn)() const = &TrophyHttpRequest::IsOpen;
	return ((status->*isValidFn)() ? 1 : 0) | ((request->*isOpenFn)() ? 2 : 0);
}
