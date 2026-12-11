/*
 * SceAvContentHandler skeleton: export stubs.
 *
 * Generated (T2). Every body is a placeholder.
 */

#include <skeleton.h>



/* the content database's path helper (avch_content_db.cpp calls it; 0x8101FC8A) */

/*
 * The handler's virtual methods (av_content_handler_base.cpp) and the content cache's
 * destructor that are not written yet, under their C++ names so the handler's vtable links.
 */
/* the content cache's wait for one object */
STUB(_ZN20AvContentHandlerBase13importObjectsEPKvPvP17HostAvchStatusMgri)
STUB(_ZN20AvContentHandlerBase11copyObjectsERKN3paf6vectorIyNS0_9allocatorIyEEEEPPKyS9_P17HostAvchStatusMgrPKv)
STUB(_ZN20AvContentHandlerBase17importPrepareItemEP16HostAvchCopyItem)
STUB(_ZN20AvContentHandlerBase19makeUniqueImportDirEP16HostAvchCopyItemN3paf12basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE)
STUB(_ZN20AvContentHandlerBase15receiveItemDataEP16HostAvchCopyItem)
STUB(_ZN20AvContentHandlerBase17commitPartialFileEP16HostAvchCopyItem)
STUB(_ZN20AvContentHandlerBase17receiveObjectInfoEP16HostAvchCopyItem)
STUB(_ZN20AvContentHandlerBase12registerFileERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEyP17HostAvchStatusMgr)
/* the content cache's calls the cell source makes */

/* the init export's steps, the cleanup job and the handler subclasses' overrides not written yet */
STUB(_ZN21AvContentHandlerMedia11prepareCopyEPKvP17HostAvchStatusMgr)
STUB(_ZN21AvContentHandlerMedia17importPrepareItemEP16HostAvchCopyItem)
STUB(_ZN21AvContentHandlerMedia17registerGroupFileERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEyP17HostAvchStatusMgr)
STUB(_ZN21AvContentHandlerPhoto18importCheckContentEP16HostAvchCopyItem)
STUB(_ZN21AvContentHandlerPhoto20onObjectInfoReceivedEP16HostAvchCopyItem)
STUB(_ZN21AvContentHandlerVideo19receiveListMetadataERKN3paf6vectorIyNS0_9allocatorIyEEEEP17HostAvchStatusMgr)
/* the photo import's callees not written yet */
