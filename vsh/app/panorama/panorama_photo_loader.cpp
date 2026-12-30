/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): photo surface & MakerNote loader job.
 */
#include "panorama_photo_loader.h"

#include <stddef.h>
#include <stdint.h>
#include <allocator/heap_allocator.h>
#include <dbutil/connection.h>
#include <dbutil/record.h>
#include <dbutil/rowid_result.h>
#include <dbutil/value.h>
#include <file/localfile.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <vsh/app/common/src/photo_makernote/photo_makernote.h>
#include <vsh/app/photocam/utility/photo_export/server/mpo_parser.h>
#include "panorama_db_manager.h"

using namespace paf;
using namespace paf::graph;

#define PANORAMA_CLUT_POOL_SIZE		0x4000u
#define PANORAMA_LOAD_MAX_WIDTH		1920
#define PANORAMA_LOAD_MAX_HEIGHT	960
#define PANORAMA_PATH_MAX_LEN		1024

#define EXIF_MARKER_APP1		0xFFE1u
#define EXIF_TAG_EXIF_IFD		0x8769u
#define EXIF_TAG_MAKER_NOTE		0x927Cu

static void *LoaderAlloc(SceSize size, void *userData)
{
	if (userData != NULL)
		return ((memory::HeapAllocator *)userData)->sce_paf_malloc(size);
	return sce_paf_malloc(size);
}

static int LoaderFree(void *ptr, void *userData)
{
	if (userData != NULL)
		((memory::HeapAllocator *)userData)->sce_paf_free(ptr);
	else
		sce_paf_free(ptr);
	return 0;
}

PanoramaPhotoSurfaceLoadJob::PanoramaPhotoSurfaceLoadJob(int64_t mrid, SurfacePool *pool,
							 uint32_t, const char *name)
	: common::SlotJobItem(name, NULL),
	  m_mrid(mrid),
	  m_contentPath(""),
	  m_orientation(0),
	  m_clutPool(NULL),
	  m_surfacePool(pool)
{
	memory::RangeAllocator::Option rangeOpt = { false, true, memory::AllocationBlockType_User };
	SurfacePool::Option poolOpt = {};
	m_clutMem.Alloc("ScePhotoSurfaceClutPool", PANORAMA_CLUT_POOL_SIZE, false, 0);
	poolOpt.pool_addr = m_clutMem.m_addr;
	poolOpt.pool_size = m_clutMem.m_size;
	poolOpt.pool_name = "ScePhotoSurfaceClutPool";
	poolOpt.fast_allocator_option = &rangeOpt;
	m_clutPool = new SurfacePool(&poolOpt);
}

PanoramaPhotoSurfaceLoadJob::~PanoramaPhotoSurfaceLoadJob()
{
	m_clutMem.Free();
}

void PanoramaPhotoSurfaceLoadJob::ApplyExifOrientation(int orientation)
{
	switch (orientation) {
	case 1:
		break;
	case 2:
		m_loadOption.flip_type = 1;
		break;
	case 3:
		m_loadOption.rotate_type = 2;
		break;
	case 4:
		m_loadOption.flip_type = 2;
		break;
	case 5:
		m_loadOption.rotate_type = 1;
		m_loadOption.flip_type = 1;
		break;
	case 6:
		m_loadOption.rotate_type = 1;
		break;
	case 7:
		m_loadOption.rotate_type = 1;
		m_loadOption.flip_type = 2;
		break;
	case 8:
		m_loadOption.rotate_type = 3;
		break;
	default:
		break;
	}
	if (orientation >= 5 && orientation <= 8) {
		int w = m_loadOption.scale.w;
		int h = m_loadOption.scale.h;
		if (w > 0 && h > 0) {
			m_loadOption.scale.w = h;
			m_loadOption.scale.h = w;
		}
	}
}

int PanoramaPhotoSurfaceLoadJob::QueryContentInfo()
{
	dbutil::Connection *conn = PanoramaDbManager::GetConnection(0);
	dbutil::RowidResult result;
	char buf[64];
	string sql;

	sce_paf_snprintf(buf, sizeof(buf), "%lld", m_mrid);
	sql = "SELECT mrid,content_path,orientation_type,width,height,"
	      "appli_description,title,appli_content_id,content_type,"
	      "duration FROM tbl_VPContent WHERE mrid=" + string(buf);

	if (conn == NULL)
		return -1;

	int ret = conn->Execute(sql, 0, NULL, &result, NULL, NULL);
	if (ret == 0) {
		if (result.m_rowids.size() > 0) {
			int64_t rowid = result.GetRowid(0);
			dbutil::RefPtr<dbutil::Record> record;
			ret = result.OpenRecord(rowid, string("content_path"),
						&record);
			if (ret != 0)
				return ret;

			dbutil::Value val;
			int getResult =
				record->GetValue(string("content_path"), &val);
			if (getResult == 0 && val.type == SQLITE_TEXT) {
				if (val.size == 0) {
					ret = -2;
				} else if (val.size <= 0 ||
					   val.size > PANORAMA_PATH_MAX_LEN) {
					ret = -1;
				} else {
					m_contentPath = string(val.data.text);
				}
			}

			if (ret == 0) {
				ret = result.OpenRecord(
					rowid, string("orientation_type"), &record);
				if (ret != 0)
					return ret;

				dbutil::Value oval;
				int orientationResult = record->GetValue(
					string("orientation_type"), &oval);
				if (orientationResult != 0 ||
				    oval.type != SQLITE_INTEGER) {
					ret = -1;
				} else {
					m_orientation = (int)oval.data.integer;
				}
			}
		} else {
			ret = -1;
		}
	}
	return ret;
}

PanoramaMakerNoteInfo PanoramaPhotoSurfaceLoadJob::ParseMakerNote()
{
	PanoramaMakerNoteInfo info;
	MpoCallbacks cb = { LoaderAlloc, NULL, LoaderFree, NULL, NULL, NULL };

	MpoParser *parser = NULL;
	if (mpoOpen(&parser, &cb, m_contentPath.c_str()) != 0)
		return info;

	mpoSelectImage(parser, 0);
	mpoFindSegment(parser, EXIF_MARKER_APP1);
	mpoSelectIfd(parser, 0);

	MpoTagInfo exifIfdTag;
	mpoGetTagValue(parser, EXIF_TAG_EXIF_IFD, &exifIfdTag, NULL, 0);
	mpoSetIfdOffset(parser, (int)exifIfdTag.valueOrSize);

	MpoTagInfo mnTag;
	mpoGetTagValue(parser, EXIF_TAG_MAKER_NOTE, &mnTag, NULL, 0);

	uint32_t mnSize = mnTag.count;
	void *mnBuf = sce_paf_malloc(mnSize);
	if (mnBuf != NULL) {
		sce_paf_memcpy(mnBuf, parser->curSegment->tiffHeader + mnTag.valueOrSize,
			       mnSize);
		PhotoMakerNote *mn = new PhotoMakerNote();
		if (mn != NULL) {
			if (mn->Parse((const uint8_t *)mnBuf, mnSize) != 0) {
				info.status = -1;
			} else {
				PhotoMakerNoteText text;
				PhotoMakerNoteValue val;
				if (mn->GetTag(PHOTO_MAKERNOTE_TAG_PTYP, &text, 1) == 0) {
					char c = text.text[0];
					if (c == '0')
						info.mode = 0;
					else if (c == '1')
						info.mode = 1;
					else if (c == '2')
						info.mode = 2;
					else if (c == '3')
						info.mode = 3;
					else if (c == '4')
						info.mode = 4;
					else
						info.mode = -1;
				}
				if (mn->GetTag(PHOTO_MAKERNOTE_TAG_PHFR, &val, 1) == 0)
					info.ratio.set_x((float)val.num / (float)val.den);
				if (mn->GetTag(PHOTO_MAKERNOTE_TAG_PVFR, &val, 1) == 0)
					info.ratio.set_y((float)val.num / (float)val.den);
				if (mn->GetTag(PHOTO_MAKERNOTE_TAG_PYPR, &val, 1) == 0)
					info.startPosRatio = (float)val.num / (float)val.den;
				info.status = 0;
			}
		} else {
			info.status = -1;
		}
		delete mn;
	} else {
		info.status = -1;
	}
	if (mnBuf != NULL)
		sce_paf_free(mnBuf);

	mpoClose(parser);
	if (info.ratio.extract_x() > 1.0f || info.ratio.extract_x() < 0.0f)
		info.ratio.set_x(1.0f);
	if (info.ratio.extract_y() > 1.0f || info.ratio.extract_y() < 0.0f)
		info.ratio.set_y(1.0f);
	if (info.startPosRatio > 1.0f || info.startPosRatio < 0.0f)
		info.startPosRatio = 0.0f;
	return info;
}

int PanoramaPhotoSurfaceLoadJob::LoadSurface()
{
	int err = -1;
	if (m_contentPath.length() != 0) {
		common::SharedPtr<File> file =
			LocalFile::Open(m_contentPath.c_str(), 1, 0, &err);
		if (file.get() != NULL) {
			m_loadOption.decode_heap = NULL;
			m_loadOption.data_load_heap = NULL;
			m_loadOption.scale.w = PANORAMA_LOAD_MAX_WIDTH;
			m_loadOption.scale.h = PANORAMA_LOAD_MAX_HEIGHT;
			m_loadOption.keep_aspect = true;
			m_loadOption.resize_type = image::ImageResizeType_NearestNeighbor;
			m_loadOption.direct_load = true;
			m_loadOption.clut_pool = m_clutPool;

			if (m_makerNote.mode == 1 || m_makerNote.mode == 4)
				m_loadOption.rotate_type = 3;
			else if (m_makerNote.status == -1 || m_makerNote.mode == -1)
				ApplyExifOrientation(m_orientation);

			m_surface = Surface::Load(m_surfacePool, file, &m_loadOption);
			file->Close();
			err = m_loadOption.error;
		} else {
			err = -2;
		}
	}
	return err;
}

int PanoramaPhotoSurfaceLoadJob::Run()
{
	if (QueryContentInfo() != 0)
		return -1;
	if (IsCanceled())
		return 0;
	m_makerNote = ParseMakerNote();
	if (IsCanceled())
		return 0;
	return LoadSurface();
}
