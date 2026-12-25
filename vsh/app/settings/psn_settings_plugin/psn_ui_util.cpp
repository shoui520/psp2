/*
 * SceSettings psn_settings_plugin — image cache & UI utility helpers
 * (0x81088730..0x8108a164 CEX).
 */
#include "psn_settings_internal.h"
#include <cache/cache_manager.h>
#include <graphics/graphmem/graphmem.h>
#include <graphics/surface/surface_pool.h>
#include <graphics/drawobj/draw_obj.h>
#include <file/httpfile.h>
#include <inputdevice/pad.h>
#include <inputdevice/touchscreen.h>

extern "C" {
void ScePafMisc_28BE7C38(paf::HttpFile *self,
	paf::common::SharedPtr<paf::HttpFileReaderContext> context);
paf::common::SharedPtr<paf::HttpFileReaderContext> ScePafMisc_84A50E1F(SceSize capacity);
}

paf::cache::CacheManager::Finalizer::~Finalizer()
{
}

namespace {

static paf::common::SharedPtr<paf::HttpFileReaderContext> s_gridHttpReaderCtx;
static bool s_gridListActive = false;

static paf::common::SharedPtr<paf::File> gridCreateHttpFileCb(const char *path, void *, SceInt32 *error)
{
	if (!s_gridListActive) {
		*error = static_cast<SceInt32>(0x80AF5405u);
		return paf::common::SharedPtr<paf::File>();
	}
	if (path == NULL) {
		*error = static_cast<SceInt32>(0x80AF5002u);
		return paf::common::SharedPtr<paf::File>();
	}
	paf::HttpFile *file = new paf::HttpFile();
	if (file == NULL) {
		if (error != NULL)
			*error = static_cast<SceInt32>(0x80AF5003u);
		return paf::common::SharedPtr<paf::File>();
	}
	ScePafMisc_28BE7C38(file, s_gridHttpReaderCtx);
	return paf::common::SharedPtr<paf::File>(file);
}

class PsnImageCacheObj {
public:
	class CacheFinalizer : public paf::cache::CacheManager::Finalizer {
	public:
		typedef void (PsnImageCacheObj::*Callback)(void);
		CacheFinalizer(PsnImageCacheObj *obj, Callback fn) : m_obj(obj), m_fn(fn) {}
		virtual ~CacheFinalizer() {}
		virtual void Finalize()
		{
			if (m_obj != NULL && m_fn != NULL)
				(m_obj->*m_fn)();
		}
		PsnImageCacheObj *m_obj;
		Callback m_fn;
	};

	explicit PsnImageCacheObj(const PsnImageCacheParam *param);
	~PsnImageCacheObj();

	void setCallback(PsnImageCacheCallback *cb);
	void clearCache(void);
	void onCacheDestroyed(void);
	static void onCacheFinishStatic(SceInt32 result, const paf::string &path, void *userdata);

	paf::cache::CacheManager *m_cacheMgr;            /* +0x00 */
	void *m_decodeBuf;                               /* +0x04 */
	paf::memory::HeapAllocator *m_decodeHeap;        /* +0x08 */
	void *m_dataLoadBuf;                             /* +0x0c */
	paf::memory::HeapAllocator *m_dataLoadHeap;      /* +0x10 */
	void *m_instanceBuf;                             /* +0x14 */
	paf::memory::HeapAllocator *m_instanceHeap;      /* +0x18 */
	void *m_surfaceMem;                              /* +0x1c */
	paf::graph::SurfacePool *m_surfacePool;          /* +0x20 */
	PsnImageCacheCallback *m_callback;               /* +0x24 */
	void (*m_destroyCb)(void);                       /* +0x28 */
};

PsnImageCacheObj::PsnImageCacheObj(const PsnImageCacheParam *param)
	: m_cacheMgr(NULL),
	  m_decodeBuf(NULL),
	  m_decodeHeap(NULL),
	  m_dataLoadBuf(NULL),
	  m_dataLoadHeap(NULL),
	  m_instanceBuf(NULL),
	  m_instanceHeap(NULL),
	  m_surfaceMem(NULL),
	  m_surfacePool(NULL),
	  m_callback(NULL),
	  m_destroyCb(NULL)
{
	paf::memory::HeapAllocator::Option opt;
	opt.disable_dbgprint = true;

	m_decodeBuf = sce_paf_malloc(param->memSize);
	if (m_decodeBuf == NULL) {
		sce_paf_printf_dummy();
		return;
	}
	m_decodeHeap = new paf::memory::HeapAllocator(m_decodeBuf, param->memSize, "PsnDecodeHeap", &opt);
	if (m_decodeHeap == NULL) {
		sce_paf_printf_dummy();
		return;
	}

	m_dataLoadBuf = sce_paf_malloc(param->poolSize);
	if (m_dataLoadBuf == NULL) {
		sce_paf_printf_dummy();
		return;
	}
	m_dataLoadHeap = new paf::memory::HeapAllocator(m_dataLoadBuf, param->poolSize, "PsnDataLoadHeap", &opt);
	if (m_dataLoadHeap == NULL) {
		sce_paf_printf_dummy();
		return;
	}

	m_instanceBuf = sce_paf_malloc(param->maxItems);
	if (m_instanceBuf == NULL) {
		sce_paf_printf_dummy();
		return;
	}
	m_instanceHeap = new paf::memory::HeapAllocator(m_instanceBuf, param->maxItems, "PsnInstanceHeap", &opt);
	if (m_instanceHeap == NULL) {
		sce_paf_printf_dummy();
		return;
	}

	SceUInt32 surfSize = param->totalSize;
	m_surfaceMem = paf::GraphMem::AllocOSMemory(
		static_cast<paf::GraphMem::DeviceType>(0), surfSize, "PsnPrivateSurfacePool", NULL);
	if (m_surfaceMem == NULL) {
		if (param->totalSize >= 0x100000u && (param->totalSize & 0xFFFFFu) == 0) {
			surfSize -= 0x1000u;
			m_surfaceMem = paf::GraphMem::AllocOSMemory(
				static_cast<paf::GraphMem::DeviceType>(0), surfSize, "PsnPrivateSurfacePool", NULL);
		}
		if (m_surfaceMem == NULL) {
			sce_paf_printf_dummy();
			return;
		}
	}

	m_surfacePool = new paf::graph::SurfacePool(
		m_surfaceMem, static_cast<SceInt32>(surfSize), "PsnSurfacePool",
		&opt, paf::graph::SurfacePool::MemoryType_Normal);
	if (m_surfacePool == NULL) {
		sce_paf_printf_dummy();
		return;
	}

	paf::cache::CacheManager::Params cmParams;
	cmParams.longlife_heap = m_dataLoadHeap;
	cmParams.instant_heap = m_decodeHeap;
	cmParams.cache_instance_heap = m_instanceHeap;
	cmParams.name = param->name;
	cmParams.surface_pool = m_surfacePool;
	cmParams.finish_func = &PsnImageCacheObj::onCacheFinishStatic;
	cmParams.finish_userdata = this;
	cmParams.finalizer = new CacheFinalizer(this, &PsnImageCacheObj::onCacheDestroyed);
	m_cacheMgr = new paf::cache::CacheManager(&cmParams);
}

PsnImageCacheObj::~PsnImageCacheObj()
{
	delete m_surfacePool;
	paf::GraphMem::FreeOSMemory(static_cast<paf::GraphMem::DeviceType>(0), m_surfaceMem);
	delete m_dataLoadHeap;
	sce_paf_free(m_dataLoadBuf);
	delete m_decodeHeap;
	sce_paf_free(m_decodeBuf);
	delete m_instanceHeap;
	sce_paf_free(m_instanceBuf);
	delete m_callback;
	m_callback = NULL;
	paf::inputdevice::pad::Unlock();
	paf::inputdevice::touchscreen::Unlock(0);
}

void PsnImageCacheObj::setCallback(PsnImageCacheCallback *cb)
{
	delete m_callback;
	m_callback = cb;
}

void PsnImageCacheObj::clearCache(void)
{
	if (m_cacheMgr != NULL)
		m_cacheMgr->Destroy();
}

void PsnImageCacheObj::onCacheFinishStatic(SceInt32 result, const paf::string &path, void *userdata)
{
	PsnImageCacheObj *self = static_cast<PsnImageCacheObj *>(userdata);
	if (self->m_callback != NULL)
		self->m_callback->onCacheFinish(result, path);
}

void PsnImageCacheObj::onCacheDestroyed(void)
{
	void (*cb)(void) = m_destroyCb;
	delete this;
	if (cb != NULL)
		cb();
}

} /* anonymous namespace */

void *psnImageCacheCreate(const PsnImageCacheParam *param)
{
	return new PsnImageCacheObj(param);
}

void psnImageCacheDestroy(void *cache)
{
	PsnImageCacheObj *obj = static_cast<PsnImageCacheObj *>(cache);
	if (obj == NULL)
		return;
	if (obj->m_cacheMgr != NULL) {
		paf::inputdevice::touchscreen::Lock(0);
		paf::inputdevice::pad::Lock();
		obj->m_cacheMgr->Destroy();
	}
	else
		delete obj;
}

paf::cache::CacheManager *psnImageCacheGetHandle(void *cache)
{
	PsnImageCacheObj *obj = static_cast<PsnImageCacheObj *>(cache);
	return (obj != NULL) ? obj->m_cacheMgr : NULL;
}

void psnImageCacheSetCallback(void *cache, PsnImageCacheCallback *cb)
{
	PsnImageCacheObj *obj = static_cast<PsnImageCacheObj *>(cache);
	obj->setCallback(cb);
}

void psnImageCacheSetDestroyCallback(void *cache, void (*cb)(void))
{
	PsnImageCacheObj *obj = static_cast<PsnImageCacheObj *>(cache);
	obj->m_destroyCb = cb;
}

void psnImageCacheClear(void *cache)
{
	PsnImageCacheObj *obj = static_cast<PsnImageCacheObj *>(cache);
	void *mem0 = NULL;
	SceSize sz0 = 0;
	void *mem1 = NULL;
	SceSize sz1 = 0;
	void *mem2 = NULL;
	SceSize sz2 = 0;
	paf::memory::HeapAllocator *decodeHeap = obj->m_decodeHeap;
	decodeHeap->GetName();
	decodeHeap->GetFreeSize();
	decodeHeap->GetRange(&mem0, &sz0);
	paf::memory::HeapAllocator *dataLoadHeap = obj->m_dataLoadHeap;
	dataLoadHeap->GetName();
	dataLoadHeap->GetFreeSize();
	dataLoadHeap->GetRange(&mem1, &sz1);
	paf::memory::HeapAllocator *instanceHeap = obj->m_instanceHeap;
	instanceHeap->GetName();
	instanceHeap->GetFreeSize();
	instanceHeap->GetRange(&mem2, &sz2);
	obj->m_surfacePool->GetFreeSize();
}

namespace {

class PsnGridListItemFactory;

class PsnGridRangeCallback : public PsnAsyncCallback {
public:
	explicit PsnGridRangeCallback(PsnGridListItemFactory *factory) : m_factory(factory) {}
	virtual ~PsnGridRangeCallback() {}
	virtual void onComplete(SceInt32 result);

	PsnGridListItemFactory *m_factory;
};

class PsnGridItemClickListener : public paf::ui::EventListener {
public:
	PsnGridItemClickListener(void (*onSelectFn)(SceInt32), SceInt32 cellIndex)
		: m_onSelectFn(onSelectFn), m_cellIndex(cellIndex) {}
	virtual ~PsnGridItemClickListener() {}
	virtual int32_t Do(int32_t, paf::ui::Handler *, paf::ui::Event *)
	{
		if (m_onSelectFn != NULL)
			m_onSelectFn(m_cellIndex);
		return 0;
	}

	void (*m_onSelectFn)(SceInt32);
	SceInt32 m_cellIndex;
};

class PsnGridItemTexReadyListener : public paf::ui::EventListener {
public:
	explicit PsnGridItemTexReadyListener(paf::ui::Widget *item) : m_item(item) {}
	virtual ~PsnGridItemTexReadyListener() {}
	virtual int32_t Do(int32_t, paf::ui::Handler *, paf::ui::Event *)
	{
		paf::math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
		paf::ui::Widget *item = m_item;
		for (paf::list<paf::ui::Widget *>::iterator it = item->m_children.begin();
		     it != item->m_children.end(); ++it) {
			(*it)->SetColor(white, NULL, 0x10001, 0, 0.0f, NULL, NULL);
		}
		return 0;
	}

	paf::ui::Widget *m_item;
};

class PsnGridListItemFactory : public paf::ui::listview::ItemFactory {
public:
	explicit PsnGridListItemFactory(const PsnGridListViewParam &param)
		: m_param(param) {}
	virtual ~PsnGridListItemFactory() {}
	virtual paf::ui::ListItem *Create(CreateParam &param);
	virtual void Dispose(DisposeParam &param);

	void bindItem(paf::ui::Widget *item, SceInt32 cellIndex);

	PsnGridListViewParam m_param;
};

paf::ui::ListItem *PsnGridListItemFactory::Create(CreateParam &param)
{
	paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(
		m_param.listView->FindChild(paf::IDParam("list_item_unused"), 0));
	if (item == NULL) {
		item = paf::ui::listview::ItemFactory::Create(param);
		if (item == NULL)
			return NULL;
		if (m_param.plugin->TemplateOpen(item, paf::IDParam(m_param.itemTemplateHash),
						 paf::Plugin::TemplateOpenParam()) != 0) {
			item->DestroyWidget();
			return NULL;
		}
	}
	item->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);

	paf::ui::Widget *button = item->FindChild(paf::IDParam(0x7B7FCC78u), 0);
	if (button != NULL) {
		button->AddEventListener(0x10000008,
			new PsnGridItemClickListener(m_param.onSelectFn, param.m_cell), true);
		psnSetButtonSound(button, 0x20413274u);
		button->AddEventListener(0x00100005,
			new PsnGridItemTexReadyListener(item), true);
	}

	item->SetName("list_item");
	item->Show(0xff, NULL, NULL, 0.0f);
	item->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	paf::math::v4 color(0.0f, 0.0f, 0.0f, 0.0f);
	for (paf::list<paf::ui::Widget *>::iterator it = item->m_children.begin();
	     it != item->m_children.end(); ++it) {
		(*it)->SetColor(color, NULL, 0x10001, 0, 0.0f, NULL, NULL);
	}
	bindItem(item, param.m_cell);
	return item;
}

void PsnGridListItemFactory::bindItem(paf::ui::Widget *item, SceInt32 cellIndex)
{
	paf::ui::Widget *button = item->FindChild(paf::IDParam(0x7B7FCC78u), 0);
	paf::intrusive_ptr<paf::graph::Surface> texture;
	button->GetTexture(texture, 3, 0);
	if (texture.get() != NULL)
		return;

	const char *url;
	SceUInt32 color;
	if (m_param.getInfoFn(cellIndex, &url, &color) != 0) {
		PsnAsyncCallback *cb = new PsnGridRangeCallback(this);
		SceInt32 first = m_param.listView->GetGeneratedPos(0).m_cell;
		m_param.requestRangeFn((first >= 0) ? first : 0, cb);
	} else {
		paf::intrusive_ptr<paf::ui::TextureSource> current = button->GetDrawObjMaskBit(0);
		paf::intrusive_ptr<paf::cache::CacheImageInterface> image;
		PsnImageOption opt(gridCreateHttpFileCb);
		if (m_param.cacheHandle->CreateCache(paf::string(url), image, &opt, NULL, NULL) == 0 &&
		    reinterpret_cast<void *>(current.get()) != reinterpret_cast<void *>(image.get()))
			button->SetDrawObjMaskBit(&image, 3, 0);
		button->GetDrawObj(0)->m_color = color;
	}
}

void PsnGridListItemFactory::Dispose(DisposeParam &param)
{
	paf::ui::Widget *item = param.m_item;
	paf::string unusedName("list_item_unused");
	item->m_name.SetID(unusedName);
	item->Hide(0xff, NULL, NULL, 0.0f);

	paf::IDParam btnId(0x7B7FCC78u); /* button */
	paf::ui::Widget *btn = item->FindChild(btnId, 0);
	paf::intrusive_ptr<paf::ui::TextureSource> curSrc = btn->GetDrawObjMaskBit(3);
	if (curSrc.get() != NULL) {
		paf::cache::CacheImageInterface *img =
			reinterpret_cast<paf::cache::CacheImageInterface *>(curSrc.get());
		img->CancelJob();
	}
	paf::intrusive_ptr<paf::cache::CacheImageInterface> emptyImg;
	btn->SetDrawObjMaskBit(&emptyImg, 3, 0);
	paf::intrusive_ptr<paf::graph::Surface> emptySurf;
	btn->SetTexture(emptySurf, 3, 0);
}

void PsnGridRangeCallback::onComplete(SceInt32 result)
{
	if (!s_gridListActive)
		return;
	PsnGridListItemFactory *factory = m_factory;
	if (result < 0) {
		if (result != static_cast<SceInt32>(0x80AF0021u) && factory->m_param.onErrorFn != NULL)
			factory->m_param.onErrorFn(result);
		return;
	}
	paf::ui::ListView *listView = factory->m_param.listView;
	for (SceInt32 i = 0; i < listView->GetGeneratedNum(); ++i) {
		paf::ui::listview::ListPos pos = listView->GetGeneratedPos(i);
		factory->bindItem(listView->GetListItem(pos.m_segment, pos.m_cell), pos.m_cell);
	}
}

} /* anonymous namespace */

void psnSetupImageGridListView(const PsnGridListViewParam *param)
{
	paf::ui::ListView *listView = param->listView;
	listView->SetScrollType(paf::ui::ListView::SCROLL_TYPE_VERTICAL);
	listView->SetItemFactory(new PsnGridListItemFactory(*param));
	listView->Clear();
	listView->DeleteSegment(0, 1);
	listView->InsertSegment(0, 1);
	listView->SetSegmentLayoutType(0, paf::ui::ListView::LAYOUT_TYPE_GRID);
	listView->SetCellSizeDefault(0, paf::math::v4(param->cellSize.extract_x(), param->cellSize.extract_y(), 0.0f, 0.0f));
	listView->InsertCell(0, 0, param->itemCount);
	listView->m_clip_mode = 1;
	listView->ScePafWidget_27EB2AEB(0, param->columns);
	s_gridHttpReaderCtx = ScePafMisc_84A50E1F(1);
	s_gridListActive = true;
}

void psnTermImageGridListView(void)
{
	s_gridListActive = false;
	s_gridHttpReaderCtx = paf::common::SharedPtr<paf::HttpFileReaderContext>();
}
