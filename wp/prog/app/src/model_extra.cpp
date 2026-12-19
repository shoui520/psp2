#include "model_resources.h"

bool WpPartProgram::usesPoseTransform() const
{
	return ((signed char)m_flags & 2) != 0;
}

bool WpPartProgram::usesDefaultLight() const
{
	return ((signed char)m_flags & 0x40) != 0;
}

unsigned char WpPartProgram::options() const
{
	return m_options;
}

unsigned int *WpTextureBlock::secondary() const
{
	return m_secondary;
}

unsigned char *WpTextureBlock::recordEntry() const
{
	unsigned int *record = m_record;
	unsigned int offset = record[1];
	if (offset == 0)
		return NULL;
	return (unsigned char *)((uintptr_t)record + 4 + offset);
}

unsigned int *WpTextureBlock::updateSecondary()
{
	unsigned int *record = wpCharaTextureBlockGetRecord(this);
	unsigned int offset = record[9];
	unsigned int *result = NULL;
	if (offset != 0)
		result = (unsigned int *)((uintptr_t)record + 36 + offset);
	m_secondary = result;
	return result;
}

unsigned int *WpPartProgram::materialSecondary() const
{
	return m_material->secondary();
}

unsigned char *WpPartProgram::materialRecordEntry() const
{
	return m_material->recordEntry();
}

bool wpFloatLess(const float *a, const float *b)
{
	return *a < *b;
}

WpPosePart *WpModelPose::part(unsigned int partIndex, unsigned int variant) const
{
	return m_parts[partIndex + variant * m_partCapacity];
}

WpTextureBlock *wpCharaTextureBlockAddEntry(WpTextureBlock *block, unsigned int type,
	unsigned int *texture)
{
	if (texture) {
		WpTextureBlockEntry *entry = &block->m_entries[block->m_count];
		entry->m_type = type;
		block->m_count = block->m_count + 1;
		entry->m_texture = texture;
	}
	return block;
}

WpTextureBinding *WpModelDirectory::textureBinding(unsigned int index)
{
	unsigned int offset = m_texturesOffset;
	uintptr_t entry = 24 * (uintptr_t)index;
	if (offset != 0)
		entry += (uintptr_t)this + offset + 40;
	return (WpTextureBinding *)entry;
}

unsigned int g_charaShaderEnvVersion = 0x00010005;
unsigned int g_charaShaderEnvStateB;

extern "C" {
int puts(const char *text);
int wprintf(const wchar_t *format, ...);
int vsnprintf(char *buffer, size_t size, const char *format, __builtin_va_list args);
int vswprintf(wchar_t *buffer, size_t size, const wchar_t *format, __builtin_va_list args);
}

int wpCharaPrint(const char *text)
{
	return puts(text);
}

int wpCharaWidePrint(const wchar_t *text)
{
	return wprintf(text);
}

int (*g_charaPrintCallback)(const char *) = wpCharaPrint;
int (*g_charaWidePrintCallback)(const wchar_t *) = wpCharaWidePrint;

int wpCharaPrintf(const char *format, ...)
{
	char buffer[1024];
	va_list args;
	va_start(args, format);
	vsnprintf(buffer, 0x3FF, format, args);
	va_end(args);
	return g_charaPrintCallback(buffer);
}

int wpCharaWidePrintf(const wchar_t *format, ...)
{
	wchar_t buffer[1024];
	va_list args;
	va_start(args, format);
	vswprintf(buffer, 0x3FF, format, args);
	va_end(args);
	return g_charaWidePrintCallback(buffer);
}

int wpCharaCheckShaderEnv(int version)
{
	if (g_charaShaderEnvVersion == (unsigned int)version)
		return 0;
	return -7;
}

int wpCharaCheckShaderEnvB(int value)
{
	if (g_charaShaderEnvStateB == (unsigned int)value)
		return 0;
	return -7;
}
