/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): application settings store wrapper (SceAppSettings).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <file/memfile.h>
#include <allocator/heap_allocator.h>
#include "panorama_settings.h"

using namespace paf;
using namespace paf::common;
using namespace paf::memory;

typedef void *(*SettingsAllocFunc)(SceSize size);
typedef void *(*SettingsReallocFunc)(void *ptr, SceSize size);
typedef void (*SettingsFreeFunc)(void *ptr);

struct SettingsInitParam {
	SharedPtr<File> xmlFile;
	SettingsAllocFunc alloc;
	SettingsReallocFunc realloc;
	SettingsFreeFunc free;
	SceUInt32 safeMemoryOffset;
	SceSize safeMemorySize;
};

extern "C" {
int SceAppSettings_984AF519(const SettingsInitParam *param, AppSettings **instance);
int SceAppSettings_EC529AF7(AppSettings *settings, const char *key, SceInt32 *value,
			    SceInt32 defaultValue);
int SceAppSettings_1E1BE36B(AppSettings *settings, const char *key, char *buf, SceSize size,
			    const char *defaultValue);
int SceAppSettings_272D902F(AppSettings *settings, const char *key, SceInt32 value);
int SceAppSettings_9D20A196(AppSettings *settings, const char *key, const char *value);
int SceAppSettings_75E3F651(AppSettings *settings);
}

#define SETTINGS_SAFE_MEMORY_SIZE	0x4000u
#define SETTINGS_STR_BUF_MIN		0x80u
#define SETTINGS_STR_BUF_MAX		0x8000u

static const char s_settingsXml[] =
	"<?xml version=\"1.0\" encoding=\"utf-8\"?>"
	"<application_settings version=\"1.0\">"
	"\t<setting_list id=\"photo_setting\" title=\"msg_settings\">"
	"\t\t<list id=\"list_slideshow_style\" title=\"msg_slideshow_style\" "
	"key=\"slideshow_style\" default_value=\"0\">"
	"\t\t\t<list_item id=\"list_slideshow_style_00\" title=\"msg_nrml\" value=\"0\" />"
	"\t\t\t<list_item id=\"list_slideshow_style_01\" title=\"msg_slide\" value=\"1\" />"
	"\t\t\t<list_item id=\"list_slideshow_style_02\" title=\"msg_toy_camera\" value=\"2\" />"
	"\t\t\t<list_item id=\"list_slideshow_style_03\" title=\"msg_sepia\" value=\"3\" />"
	"\t\t\t<list_item id=\"list_slideshow_style_04\" title=\"msg_vivid\" value=\"4\" />"
	"\t\t</list>"
	"\t\t<list id=\"list_slideshow_speed\" title=\"msg_slideshow_speed\" "
	"key=\"slideshow_speed\" default_value=\"1\">"
	"\t\t\t<list_item id=\"list_slideshow_speed_00\" title=\"msg_fast\" value=\"0\" />"
	"\t\t\t<list_item id=\"list_slideshow_speed_01\" title=\"msg_nrml\" value=\"1\" />"
	"\t\t\t<list_item id=\"list_slideshow_speed_02\" title=\"msg_slow\" value=\"2\" />"
	"\t\t</list>"
	"\t</setting_list>"
	"</application_settings>";

static HeapAllocator *s_settingsAllocator = NULL;

static void *SettingsAlloc(SceSize size)
{
	if (s_settingsAllocator != NULL)
		return s_settingsAllocator->sce_paf_malloc(size);
	return NULL;
}

static void *SettingsRealloc(void *ptr, SceSize size)
{
	if (s_settingsAllocator != NULL)
		return s_settingsAllocator->sce_paf_realloc(ptr, size);
	return NULL;
}

static void SettingsFree(void *ptr)
{
	if (s_settingsAllocator != NULL)
		s_settingsAllocator->sce_paf_free(ptr);
}

PanoramaSettings::PanoramaSettings(Plugin *plugin)
	: m_plugin(plugin), m_settings(NULL)
{
}

PanoramaSettings::~PanoramaSettings()
{
}

int PanoramaSettings::OpenSettings()
{
	int err = 0;

	s_settingsAllocator = m_plugin->m_private_heap;
	SharedPtr<MemFile> memFile = MemFile::Open(s_settingsXml, sizeof(s_settingsXml) - 1, &err);

	if (err != 0)
		return err;

	SettingsInitParam param;

	param.xmlFile = memFile;
	param.alloc = SettingsAlloc;
	param.realloc = SettingsRealloc;
	param.free = SettingsFree;
	param.safeMemoryOffset = 0;
	param.safeMemorySize = SETTINGS_SAFE_MEMORY_SIZE;

	err = SceAppSettings_984AF519(&param, &m_settings);
	if (err != 0)
		m_settings = NULL;
	return err;
}

int PanoramaSettings::Load()
{
	return OpenSettings();
}

int PanoramaSettings::Save()
{
	return 0;
}

int PanoramaSettings::SaveAsync(paf::job::JobQueue *queue)
{
	(void)queue;
	return 0;
}

int PanoramaSettings::Reset()
{
	if (m_settings == NULL)
		return -1;
	SceAppSettings_75E3F651(m_settings);
	return 0;
}

int PanoramaSettings::GetInt(const char *key, int defaultValue)
{
	int value = defaultValue;

	if (m_settings != NULL) {
		int out = defaultValue;

		if (SceAppSettings_EC529AF7(m_settings, key, &out, defaultValue) == 0)
			value = out;
	}
	return value;
}

int PanoramaSettings::SetInt(const char *key, int value)
{
	if (m_settings == NULL)
		return -1;
	return SceAppSettings_272D902F(m_settings, key, value);
}

string PanoramaSettings::GetString(const char *key, const char *defaultValue)
{
	string result(defaultValue);

	if (m_settings != NULL) {
		for (size_t size = SETTINGS_STR_BUF_MIN; size < SETTINGS_STR_BUF_MAX; size *= 2) {
			char *buf = new char[size + 1];

			if (buf == NULL)
				break;
			sce_paf_memset(buf, 0, size + 1);
			if (SceAppSettings_1E1BE36B(m_settings, key, buf, size, defaultValue) == 0) {
				result = buf;
				delete[] buf;
				break;
			}
			delete[] buf;
		}
	}
	return result;
}

int PanoramaSettings::SetString(const char *key, const char *value)
{
	if (m_settings == NULL || value == NULL)
		return -1;
	return SceAppSettings_9D20A196(m_settings, key, value);
}
