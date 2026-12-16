#ifndef GAIKAI_UTILS_JSON_UTIL_H
#define GAIKAI_UTILS_JSON_UTIL_H

#include <stddef.h>
#include <cJSON.h>
#include <string>

class ScopedJson {
public:
	ScopedJson(cJSON *node);
	~ScopedJson();

	cJSON *get() const { return m_json; }

	cJSON *m_json;
};

class JsonReader {
public:
	typedef void (*MissingKeyCallback)(void *userData, const char *key);

	JsonReader();
	JsonReader(void *userData, MissingKeyCallback onMissing);

	cJSON *getTypedItem(cJSON *obj, const char *key, int type, bool required);

	void *m_userData;
	MissingKeyCallback m_onMissing;
};

void gk_cJSON_AddBoolToObject(cJSON *obj, const char *name, bool val);
bool cJSON_IsBool(const cJSON *item);
bool cJSON_GetBool(const cJSON *item);
cJSON *cJSON_DuplicateItem(cJSON *item);
std::string cJSON_ToString(cJSON *item, bool formatted);
void cJSON_LinkSiblings(cJSON *prev, cJSON *next);
void cJSON_MergeObjects(cJSON *dst, cJSON *src, bool overwrite);
cJSON *cJSON_AppendChildren(cJSON *dst, cJSON *src);

#endif
