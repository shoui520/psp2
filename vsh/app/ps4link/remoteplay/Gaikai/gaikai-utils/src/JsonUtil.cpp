#include "JsonUtil.h"
#include "heap.h"

#include <string.h>

ScopedJson::ScopedJson(cJSON *node)
	: m_json(node)
{
}

ScopedJson::~ScopedJson()
{
	cJSON_Delete(m_json);
	m_json = 0;
}

JsonReader::JsonReader()
	: m_userData(0)
	, m_onMissing(0)
{
}

JsonReader::JsonReader(void *userData, MissingKeyCallback onMissing)
	: m_userData(userData)
	, m_onMissing(onMissing)
{
}

cJSON *JsonReader::getTypedItem(cJSON *obj, const char *key, int type, bool required)
{
	cJSON *found = 0;
	if (obj) {
		cJSON *item = cJSON_GetObjectItem(obj, key);
		if (item && item->type == type) {
			found = item;
		}
	}
	if (required && !found && m_onMissing) {
		m_onMissing(m_userData, key);
	}
	return found;
}

void gk_cJSON_AddBoolToObject(cJSON *obj, const char *name, bool val)
{
	cJSON_AddItemToObject(obj, name, val ? cJSON_CreateTrue() : cJSON_CreateFalse());
}

bool cJSON_IsBool(const cJSON *item)
{
	return item != 0 && (item->type == cJSON_False || item->type == cJSON_True);
}

bool cJSON_GetBool(const cJSON *item)
{
	return item->type == cJSON_True;
}

cJSON *cJSON_DuplicateItem(cJSON *item)
{
	char *printed = cJSON_PrintUnformatted(item);
	cJSON *copy = cJSON_Parse(printed);
	gk_free(printed);
	return copy;
}

std::string cJSON_ToString(cJSON *item, bool formatted)
{
	char *printed = formatted ? cJSON_Print(item) : cJSON_PrintUnformatted(item);
	std::string out;
	if (printed) {
		out = printed;
		gk_free(printed);
	}
	return out;
}

void cJSON_LinkSiblings(cJSON *prev, cJSON *next)
{
	prev->next = next;
	next->prev = prev;
}

void cJSON_MergeObjects(cJSON *dst, cJSON *src, bool overwrite)
{
	if (!dst || !src)
		return;

	cJSON *dstChild = dst->child;
	bool restarted = false;
	while (dstChild) {
		cJSON *srcChild = src->child;
		if (srcChild) {
			while (!restarted) {
				if (strcmp(dstChild->string, srcChild->string) != 0) {
					srcChild = srcChild->next;
					if (!srcChild)
						break;
				} else if (dstChild->type == cJSON_Object && srcChild->type == cJSON_Object) {
					cJSON_MergeObjects(dstChild, srcChild, overwrite);
					cJSON_DeleteItemFromObject(src, srcChild->string);
					restarted = true;
				} else if (overwrite) {
					cJSON_DeleteItemFromObject(dst, dstChild->string);
					restarted = true;
				} else {
					cJSON_DeleteItemFromObject(src, srcChild->string);
					srcChild = src->child;
					if (!srcChild)
						break;
				}
			}
		}
		if (restarted) {
			dstChild = dst->child;
			restarted = false;
		} else {
			dstChild = dstChild->next;
		}
	}

	if (src->child) {
		cJSON *tail = dst->child;
		if (tail) {
			while (tail->next) {
				tail = tail->next;
			}
			tail->next = src->child;
			src->child->prev = tail;
			src->child = 0;
		} else {
			dst->child = src->child;
			src->child = 0;
		}
	}
}

cJSON *cJSON_AppendChildren(cJSON *dst, cJSON *src)
{
	if (dst && src) {
		cJSON *tail = dst->child;
		cJSON *srcChild = src->child;
		if (tail) {
			while (tail->next)
				tail = tail->next;
		}
		if (srcChild) {
			if (dst->child) {
				tail->next = srcChild;
				srcChild->prev = tail;
			} else {
				dst->child = srcChild;
			}
			src->child = 0;
			return 0;
		}
	}
	return dst;
}
