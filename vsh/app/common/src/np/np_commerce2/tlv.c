/*
 * SceNpCommerce2: the store's response records. A record is a 16-bit tag (the low twelve
 * bits) and a 16-bit length, both big-endian, then the value; records follow each other, and a
 * record's value may hold records again.
 */

#include "np_commerce2_internal.h"

/* finds the record of a tag; returns where its value starts, its length in *length */
__attribute__((noinline)) int npCommerce2FindRecord(const char *data, SceSize size, SceUInt16 tag,
						   SceUInt16 minLength, SceUInt16 *length, int partial)
{
	const char *p = data;
	SceUInt16 recordTag;
	SceUInt16 recordLength;
	int offset;
	int ret;

	for (;;) {
		if (size < (SceSize)(p - data) + 4)
			return NP_COMMERCE2_ERROR_RECORD_NOT_FOUND;
		sceClibMemcpy_safe(&recordTag, p, 2);
		recordTag = sceNetNtohs(recordTag) & 0xFFF;
		sceClibMemcpy_safe(&recordLength, p + 2, 2);
		ret = sceNetNtohs(recordLength);
		p += 4;
		recordLength = ret;
		if (recordTag == tag)
			break;
		p += ret;
	}
	offset = p - data;
	if (size < offset + minLength)
		return NP_COMMERCE2_ERROR_RECORD_CUT_OFF;
	if (ret < minLength)
		return NP_COMMERCE2_ERROR_RECORD_TOO_SHORT;
	if (size < offset + ret && partial == 0)
		return NP_COMMERCE2_ERROR_RECORD_TRUNCATED;
	if (length != NULL)
		*length = ret;
	return offset;
}

__attribute__((noinline)) int npCommerce2FindRecordWhole(const char *data, SceSize size, SceUInt16 tag, SceUInt16 minLength,
			       SceUInt16 *length)
{
	return npCommerce2FindRecord(data, size, tag, minLength, length, 0);
}

/* finds, among the records of a tag-1 container, the record of a tag; *length: the value's length,
 * *count: the record's own length field */
__attribute__((noinline)) int npCommerce2FindNestedRecord(const char *data, SceSize size, SceUInt16 tag,
							 SceUInt16 *length, SceUInt32 *count, int partial)
{
	const char *p = data;
	SceUInt16 recordTag;
	SceUInt16 containerLength;
	SceUInt16 recordLength;
	SceSize offset;
	int ret;
	int len;

	for (;;) {
		offset = p - data;
		if (offset > size)
			return NP_COMMERCE2_ERROR_RECORD_NOT_FOUND;
		ret = npCommerce2FindRecord(p, size - offset, 1, 4, &containerLength, partial);
		if (ret < 0)
			return ret;
		p += ret;
		sceClibMemcpy_safe(&recordTag, p, 2);
		recordTag = sceNetNtohs(recordTag) & 0xFFF;
		sceClibMemcpy_safe(&recordLength, p + 2, 2);
		len = sceNetNtohs(recordLength);
		recordLength = len;
		if (recordTag == tag)
			break;
		p += containerLength;
	}
	ret = p - data + 4;
	if (length != NULL)
		*length = containerLength - 4;
	if (count != NULL)
		*count = len;
	return ret;
}

__attribute__((noinline)) int npCommerce2FindNestedRecordWhole(const char *data, SceSize size, SceUInt16 tag, SceUInt16 *length,
				     SceUInt32 *count)
{
	return npCommerce2FindNestedRecord(data, size, tag, length, count, 0);
}

/* finds the record of a tag in a container, skipping index records of the same kind */
int npCommerce2FindIndexedRecord(const char *data, SceSize size, SceUInt16 tag, SceUInt16 minLength,
				 SceUInt32 index, SceUInt16 *length)
{
	SceUInt16 recordLength;
	SceUInt16 containerLength;
	SceUInt32 count;
	const char *p;
	const char *q;
	SceUInt32 i;
	int ret;

	ret = npCommerce2FindNestedRecordWhole(data, size, tag, &containerLength, &count);
	if (ret >= 0) {
		p = data + ret;
		q = p;
		if (count > index) {
			i = 0;
			for (;;) {
				if (i != 0)
					p += recordLength;
				ret = npCommerce2FindRecordWhole(p, containerLength - (p - q), tag, minLength,
								 &recordLength);
				if (ret < 0)
					break;
				i++;
				p += ret;
				if (i > index) {
					ret = p - data;
					*length = recordLength;
					break;
				}
			}
		} else {
			ret = NP_COMMERCE2_ERROR_RECORD_INDEX;
		}
	}
	return ret;
}

/* finds a table record (tag 2, an eight-byte header of four 16-bit words) of a tag; its three
 * header words after the tag go to table */
__attribute__((noinline)) int npCommerce2FindTableRecord(const char *data, SceSize size, SceUInt16 tag,
							SceUInt16 *length, NpCommerce2TableHeader *table,
							int partial)
{
	const char *p = data;
	SceUInt16 recordTag;
	SceUInt16 containerLength;
	SceUInt16 recordLength;
	SceUInt16 cells;
	SceUInt16 rowSize;
	SceSize offset;
	int ret;

	for (;;) {
		offset = p - data;
		if (size < offset)
			return NP_COMMERCE2_ERROR_RECORD_NOT_FOUND;
		ret = npCommerce2FindRecord(p, size - offset, 2, 8, &containerLength, partial);
		if (ret < 0)
			return ret;
		p += ret;
		sceClibMemcpy_safe(&recordTag, p, 2);
		recordTag = sceNetNtohs(recordTag) & 0xFFF;
		sceClibMemcpy_safe(&recordLength, p + 2, 2);
		recordLength = sceNetNtohs(recordLength);
		sceClibMemcpy_safe(&cells, p + 4, 2);
		cells = sceNetNtohs(cells);
		sceClibMemcpy_safe(&rowSize, p + 6, 2);
		rowSize = sceNetNtohs(rowSize);
		if (recordTag == tag)
			break;
		p += containerLength;
	}
	ret = p - data + 8;
	if (length != NULL)
		*length = containerLength - 8;
	if (table != NULL) {
		sceClibMemset(table, 0, sizeof(*table));
		table->cells = cells;
		table->rows = recordLength;
		table->rowSize = rowSize;
	}
	return ret;
}

/* finds the row of a table record of a tag: skips index rows of the same kind */
int npCommerce2FindTableRow(const char *data, SceSize size, SceUInt16 tag, SceUInt16 minLength,
			    SceUInt32 index, SceUInt16 *length, int partial)
{
	NpCommerce2TableHeader table;
	SceUInt16 rowLength;
	const char *p;
	SceUInt32 i;
	int ret;

	ret = npCommerce2FindTableRecord(data, size, tag, NULL, &table, partial);
	if (ret >= 0) {
		p = data + ret;
		if (table.rows > index) {
			i = 0;
			for (;;) {
				if (i != 0)
					p += rowLength;
				ret = npCommerce2FindRecordWhole(p, size - (p - data), tag, minLength, &rowLength);
				if (ret < 0)
					break;
				i++;
				p += ret;
				if (i > index) {
					ret = p - data;
					*length = rowLength;
					break;
				}
			}
		} else {
			ret = NP_COMMERCE2_ERROR_RECORD_INDEX;
		}
	}
	return ret;
}

/* the record at an index of a container; the container's record may be cut off when partial */
int npCommerce2FindIndexedRecordPartial(const char *data, SceSize size, SceUInt16 tag, SceUInt16 minLength,
					SceUInt32 index, SceUInt16 *length, int partial)
{
	SceUInt16 recordLength;
	SceUInt32 count;
	const char *p;
	SceUInt32 i;
	int ret;

	ret = npCommerce2FindNestedRecord(data, size, tag, NULL, &count, partial);
	if (ret >= 0) {
		p = data + ret;
		if (count > index) {
			i = 0;
			for (;;) {
				if (i != 0)
					p += recordLength;
				ret = npCommerce2FindRecordWhole(p, size - (p - data), tag, minLength, &recordLength);
				if (ret < 0)
					break;
				i++;
				p += ret;
				if (i > index) {
					ret = p - data;
					*length = recordLength;
					break;
				}
			}
		} else {
			ret = NP_COMMERCE2_ERROR_RECORD_INDEX;
		}
	}
	return ret;
}
