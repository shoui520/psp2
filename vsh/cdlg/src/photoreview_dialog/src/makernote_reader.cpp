/*
 * MakerNoteReader: reads PlayStation MakerNote text tags (GDSC, GPNM, GCID) from EXIF.
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string>
#include <allocator/heap_allocator.h>
#include "../../../../app/common/src/photo_makernote/photo_makernote.h"
#include "exif_reader.h"

using namespace paf;

MakerNoteReader::MakerNoteReader(memory::HeapAllocator *heap) : m_heap(heap)
{
}

MakerNoteReader::~MakerNoteReader()
{
}

int MakerNoteReader::GetString(int index, string &out)
{
	if (index == 0)
		out = m_gdsc;
	else if (index == 1)
		out = m_gpnm;
	else if (index == 2)
		out = m_gcid;
	else
		return -1;
	return 0;
}

void *MakerNoteReader::Alloc(size_t size)
{
	if (m_heap != NULL)
		return m_heap->sce_paf_malloc(size);
	return NULL;
}

void MakerNoteReader::Free(void *ptr)
{
	if (m_heap != NULL)
		m_heap->sce_paf_free(ptr);
}

int MakerNoteReader::OnPrimaryTag(const TiffContext *ctx, const ExifIfd *ifd,
				  const ExifEntry *entry)
{
	ExifIfd exif;
	ExifIfd next;

	if (entry->tag != EXIF_TAG_EXIF_IFD)
		return 0;
	if (entry->type != EXIF_TYPE_LONG || entry->count != 1)
		return EXIF_ERROR_DATA;
	exif.type = EXIF_IFD_EXIF;
	exif.offset = ctx->Read32(entry->raw);
	return ReadIfd(ctx, &exif, &next);
}

int MakerNoteReader::ReadMakerNote(const TiffContext *ctx, const ExifEntry *entry)
{
	PhotoMakerNote *note = new PhotoMakerNote();
	void *buf;
	int ret;

	if (note != NULL) {
		buf = Alloc(entry->size);
		if (buf != NULL) {
			ret = ReadValue(ctx, entry, buf, entry->size);
			if (ret >= 0) {
				ret = note->Parse((const uint8_t *)buf, entry->size);
				if (ret >= 0) {
					PhotoMakerNoteText text;

					if (note->GetTag(PHOTO_MAKERNOTE_TAG_GDSC, &text, 1) == 0 &&
					    text.length < 0x10000)
						m_gdsc.assign(text.text, text.length);
					if (note->GetTag(PHOTO_MAKERNOTE_TAG_GPNM, &text, 1) == 0 &&
					    text.length < 0x10000)
						m_gpnm.assign(text.text, text.length);
					if (note->GetTag(PHOTO_MAKERNOTE_TAG_GCID, &text, 1) == 0 &&
					    text.length < 0x10000)
						m_gcid.assign(text.text, text.length);
					ret = 0;
				}
			}
		} else {
			ret = EXIF_ERROR_NO_MEMORY;
		}
		if (buf != NULL)
			Free(buf);
	} else {
		ret = EXIF_ERROR_NO_MEMORY;
	}
	if (note != NULL)
		delete note;
	return ret;
}

int MakerNoteReader::OnExifTag(const TiffContext *ctx, const ExifIfd *ifd, const ExifEntry *entry)
{
	if (entry->tag == EXIF_TAG_MAKER_NOTE)
		return ReadMakerNote(ctx, entry);
	return 0;
}
