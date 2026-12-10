/*
 * The settings core's IniFileAccessor (0x81002308..0x81003278): the INI file the application
 * names, or the INI text in its safe memory area when it gives one, through SceIniFileProcessor.
 */
#include <stddef.h>
#include <std/new>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/ctype.h>
#include <kernel/iofilemgr_stat.h>
#include <appmgr/appmgr.h>
#include <sceerror.h>
#include "app_settings_error.h"
#include "inifile_accessor.h"

IniFileAccessor::IniFileAccessor(const char *path, AllocFunc alloc, FreeFunc free,
				 SceUInt32 safeMemoryOffset, SceSize safeMemorySize)
{
	m_opened = false;
	m_processor = NULL;
	m_ops = NULL;
	m_alloc = NULL;
	m_free = NULL;
	if (path == NULL) {
		m_path[0] = '\0';
		return;
	}
	if (alloc == NULL || free == NULL)
		return;

	m_alloc = alloc;
	m_free = free;
	sce_paf_strncpy(m_path, path, sizeof(m_path));
	m_path[sizeof(m_path) - 1] = '\0';

	m_processor = new (m_alloc != NULL ? m_alloc(sizeof(IniFileProcessor)) : NULL)
		IniFileProcessor();

	IniConfig config;
	config.poolSize = 1000;
	IniAllocatorOps *ops = (IniAllocatorOps *)(m_alloc != NULL ?
		m_alloc(sizeof(IniAllocatorOps)) : NULL);
	ops = new (ops) IniAllocatorOps;
	if (ops != NULL) {
		ops->alloc = allocate;
		ops->free = deallocate;
	}
	m_ops = ops;
	config.ops = ops;
	config.context = this;
	m_processor->initialize(&config);

	m_safeMemoryOffset = safeMemoryOffset;
	m_safeMemorySize = safeMemorySize;
}

IniFileAccessor::~IniFileAccessor()
{
	if (m_processor != NULL) {
		m_processor->terminate();
		m_processor->~IniFileProcessor();
		if (m_free != NULL)
			m_free(m_processor);
		m_processor = NULL;
	}
	if (m_ops != NULL) {
		if (m_free != NULL)
			m_free(m_ops);
		m_ops = NULL;
	}
}

bool IniFileAccessor::isExist()
{
	if (m_safeMemorySize != 0) {
		IniFileSafeMemoryHeader header;
		header.magic = 0;
		header.capacity = 0;
		header.length = 0;
		header.reserved = 0;
		if (sceAppMgrLoadSafeMemory(&header, sizeof(header), m_safeMemoryOffset) < 0)
			return false;
		if (header.magic == INIFILE_SAFE_MEMORY_MAGIC)
			return true;
	}

	SceIoStat stat;
	return m_path[0] != '\0' && sceIoGetstat(m_path, &stat) == SCE_OK;
}

int IniFileAccessor::create(int flags)
{
	int ret;

	if (m_processor == NULL || m_opened == true)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;

	if (m_safeMemorySize != 0) {
		IniFileSafeMemoryHeader header;
		header.magic = INIFILE_SAFE_MEMORY_MAGIC;
		header.capacity = m_safeMemorySize;
		header.length = 0;
		header.reserved = 0;
		ret = sceAppMgrSaveSafeMemory(&header, sizeof(header), m_safeMemoryOffset);
		if (ret < 0)
			return ret;
		ret = m_processor->deserialize("", 1);
		if (ret != SCE_OK)
			return ret;
		return SCE_OK;
	}
	if (m_path[0] == '\0')
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	return m_processor->create(m_path, "rw", flags);
}

int IniFileAccessor::open(int flags)
{
	int ret;

	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;
	if (m_opened)
		return SCE_OK;

	IniFileSafeMemoryHeader header;
	header.magic = 0;
	header.capacity = 0;
	header.length = 0;
	header.reserved = 0;
	ret = sceAppMgrLoadSafeMemory(&header, sizeof(header), m_safeMemoryOffset);
	if (ret < 0)
		return ret;

	if (header.magic == INIFILE_SAFE_MEMORY_MAGIC) {
		SceSize length = header.length;
		if (length > m_safeMemorySize)
			return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
		char *text = (char *)m_alloc(length);
		if (text == NULL)
			return SCE_APP_SETTINGS_ERROR_NO_MEMORY;
		sce_paf_memset(text, 0xFE, length);
		ret = sceAppMgrLoadSafeMemory(text, length, m_safeMemoryOffset + sizeof(header));
		if (ret < 0) {
			m_free(text);
			return ret;
		}
		if (length != 0) {
			ret = m_processor->deserialize(text, length);
			if (ret != SCE_OK) {
				m_free(text);
				return ret;
			}
		}
		m_free(text);
		return SCE_OK;
	}
	if (m_path[0] == '\0')
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	ret = m_processor->open(m_path, "rw", flags);
	if (ret == SCE_OK)
		m_opened = true;
	return ret;
}

int IniFileAccessor::flush()
{
	int ret;

	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;

	if (m_safeMemorySize == 0) {
		close();
		return open(0);
	}

	void *text = NULL;
	int length = 0;
	ret = m_processor->serialize(&text, &length);
	if (ret != SCE_OK)
		return ret;
	if (length + sizeof(IniFileSafeMemoryHeader) > m_safeMemorySize)
		return SCE_ERROR_ERRNO_ENOSPC;

	IniFileSafeMemoryHeader header;
	header.magic = INIFILE_SAFE_MEMORY_MAGIC;
	header.capacity = m_safeMemorySize;
	header.length = length;
	header.reserved = 0;
	ret = sceAppMgrSaveSafeMemory(&header, sizeof(header), m_safeMemoryOffset);
	if (ret < 0)
		return ret;
	ret = sceAppMgrSaveSafeMemory(text, length, m_safeMemoryOffset + sizeof(header));
	if (ret < 0)
		return ret;
	m_processor->freeText();
	return SCE_OK;
}

int IniFileAccessor::close()
{
	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;
	if (!m_opened)
		return SCE_OK;
	if (m_safeMemorySize != 0) {
		flush();
		return SCE_OK;
	}
	m_processor->close();
	m_opened = false;
	return SCE_OK;
}

int IniFileAccessor::getInt(const char *section, const char *key, SceInt32 *value)
{
	char text[64];
	int ret;

	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;
	if (value == NULL || key == NULL || sce_paf_strlen(key) == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	*value = 0;
	sce_paf_memset(text, 0, sizeof(text));
	ret = m_processor->get(key, text, sizeof(text), 0);
	if (ret != SCE_OK)
		return ret;
	if (text[0] == '\0')
		return SCE_APP_SETTINGS_ERROR_INI_BAD_VALUE;

	char *end = NULL;
	long long number = sce_paf_strtoll(text, &end, 10);
	if (*end != '\0')
		return SCE_APP_SETTINGS_ERROR_INI_BAD_VALUE;
	if (number < -2147483647LL - 1 || number > 2147483647LL)
		return SCE_APP_SETTINGS_ERROR_INI_BAD_VALUE;
	*value = (SceInt32)number;
	return SCE_OK;
}

int IniFileAccessor::setInt(const char *section, const char *key, SceInt32 value)
{
	char text[64];
	int ret;

	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;
	if (key == NULL || sce_paf_strlen(key) == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	sce_paf_memset(text, 0, sizeof(text));
	ret = sce_paf_snprintf(text, sizeof(text), "%d", value);
	if (ret < 0 || ret >= (int)sizeof(text))
		return SCE_APP_SETTINGS_ERROR_INI_BAD_VALUE;
	ret = m_processor->set(key, text);
	if (ret != SCE_OK)
		return ret;
	return SCE_OK;
}

/* the stored text back to the string: \\, \n and \r */
int IniFileAccessor::unescape(const char *src, char *dst, SceSize size)
{
	int length = 0;
	bool escaped = false;
	char c;
	char *out = dst;

	for (c = *src; c != '\0'; c = *++src) {
		if (length >= (int)size - 1)
			return -1;
		if (!escaped) {
			if (c == '\\') {
				escaped = true;
			} else {
				*out++ = c;
				length++;
			}
			continue;
		}
		escaped = false;
		switch (c) {
		case 'r':
			c = '\r';
			break;
		case 'n':
			c = '\n';
			break;
		case '\\':
			c = '\\';
			break;
		default:
			continue;
		}
		*out++ = c;
		length++;
	}
	dst[length] = '\0';
	return length;
}

int IniFileAccessor::getString(const char *section, const char *key, char *buf, SceSize size)
{
	int ret;

	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;
	if (buf == NULL || key == NULL || sce_paf_strlen(key) == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	*buf = '\0';
	SceSize textSize = size * 2 + 1;
	char *text = NULL;
	if (m_alloc == NULL || (text = (char *)m_alloc(textSize)) == NULL)
		return SCE_APP_SETTINGS_ERROR_NO_MEMORY;

	ret = m_processor->get(key, text, textSize, 0);
	if (ret != SCE_OK) {
		if (m_free != NULL)
			m_free(text);
		return ret;
	}
	if (unescape(text, buf, size) < 0)
		ret = SCE_APP_SETTINGS_ERROR_INI_BAD_VALUE;
	if (m_free != NULL)
		m_free(text);
	return ret;
}

/* the string as stored text: \\, \n and \r */
int IniFileAccessor::escape(const char *src, char *dst, SceSize size)
{
	int length = 0;
	char c;
	char code;
	char *out = dst;

	for (c = *src; c != '\0'; c = *++src) {
		switch (c) {
		case '\\':
			code = '\\';
			break;
		case '\r':
			code = 'r';
			break;
		case '\n':
			code = 'n';
			break;
		default:
			if (length >= (int)size - 1)
				return -1;
			*out++ = c;
			length++;
			continue;
		}
		if (length >= (int)size - 2)
			return -1;
		out[0] = '\\';
		out[1] = code;
		out += 2;
		length += 2;
	}
	dst[length] = '\0';
	return length;
}

int IniFileAccessor::setString(const char *section, const char *key, const char *value)
{
	int ret;

	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;
	if (value == NULL || key == NULL || sce_paf_strlen(key) == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	SceSize textSize = sce_paf_strlen(value) * 2 + 1;
	char *text = NULL;
	if (m_alloc == NULL || (text = (char *)m_alloc(textSize)) == NULL)
		return SCE_APP_SETTINGS_ERROR_NO_MEMORY;

	if (escape(value, text, textSize) < 0) {
		if (m_free != NULL)
			m_free(text);
		return SCE_APP_SETTINGS_ERROR_INI_BAD_VALUE;
	}
	ret = m_processor->set(key, text);
	if (m_free != NULL)
		m_free(text);
	return ret;
}

struct IniFileBoolName {
	const char *name;
	SceSize length;
	int value;
};

static const IniFileBoolName s_boolNames[] = {
	{ "yes", 3, 1 },
	{ "true", 4, 1 },
	{ "on", 2, 1 },
	{ "1", 1, 1 },
	{ "no", 2, 0 },
	{ "false", 5, 0 },
	{ "off", 3, 0 },
	{ "0", 1, 0 },
};

/* 1 or 0 for the words above (case and blanks ignored), -1 for anything else */
int IniFileAccessor::parseBool(const char *text)
{
	char word[16];
	int length = 0;
	int i;

	for (i = 0; i < 16; i++, text++) {
		if (*text == '\0')
			break;
		if (*text != ' ' && *text != '\t')
			word[length++] = sce_paf_tolower(*text);
	}
	if (length >= 16)
		return -1;
	word[length] = '\0';

	for (i = 0; i < 8; i++) {
		if (sce_paf_strcmp(word, s_boolNames[i].name) == 0)
			return s_boolNames[i].value;
	}
	return -1;
}

int IniFileAccessor::getBool(const char *section, const char *key, bool *value)
{
	char text[16];
	int ret;

	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;
	if (value == NULL || key == NULL || sce_paf_strlen(key) == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	*value = false;
	sce_paf_memset(text, 0, sizeof(text));
	ret = m_processor->get(key, text, sizeof(text), 0);
	if (ret != SCE_OK)
		return ret;
	ret = parseBool(text);
	if (ret == 0)
		*value = false;
	else if (ret == 1)
		*value = true;
	else
		return SCE_APP_SETTINGS_ERROR_INI_BAD_VALUE;
	return SCE_OK;
}

int IniFileAccessor::setBool(const char *section, const char *key, bool value)
{
	char text[16];
	int ret;

	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;
	if (key == NULL || sce_paf_strlen(key) == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	sce_paf_memset(text, 0, sizeof(text));
	if (value == true)
		sce_paf_strncpy(text, "true", sizeof(text));
	else
		sce_paf_strncpy(text, "false", sizeof(text));
	ret = m_processor->set(key, text);
	if (ret != SCE_OK)
		return ret;
	return SCE_OK;
}

int IniFileAccessor::getDouble(const char *section, const char *key, double *value)
{
	char text[64];
	int ret;

	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;
	if (value == NULL || key == NULL || sce_paf_strlen(key) == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	*value = 0.0;
	sce_paf_memset(text, 0, sizeof(text));
	ret = m_processor->get(key, text, sizeof(text), 0);
	if (ret != SCE_OK)
		return ret;
	if (text[0] == '\0')
		return SCE_APP_SETTINGS_ERROR_INI_BAD_VALUE;
	*value = sce_paf_atof(text);
	return SCE_OK;
}

int IniFileAccessor::setDouble(const char *section, const char *key, double value)
{
	char text[64];
	int ret;

	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;
	if (key == NULL || sce_paf_strlen(key) == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	sce_paf_memset(text, 0, sizeof(text));
	ret = sce_paf_snprintf(text, sizeof(text), "%.16e", value);
	if (ret < 0 || ret >= (int)sizeof(text))
		return SCE_APP_SETTINGS_ERROR_INI_BAD_VALUE;
	ret = m_processor->set(key, text);
	if (ret != SCE_OK)
		return ret;
	return SCE_OK;
}

/* one base64 character's six bits, or -1 */
static inline signed char Base64Value(signed char c)
{
	if (c >= 'A' && c <= 'Z')
		return c - 'A';
	if (c >= 'a' && c <= 'z')
		return c - 'a' + 26;
	if (c >= '0' && c <= '9')
		return c - '0' + 52;
	if (c == '+')
		return 62;
	if (c == '/')
		return 63;
	return -1;
}

/* the next byte of the base64 text: 1, 0 at its end, -1 for a bad character */
int IniFileAccessor::decodeBase64(SceUChar8 *out, IniFileBase64State *state, const char *text)
{
	signed char value;
	SceInt32 count;
	SceInt32 pos;
	signed char c;

	*out = 0;
	pos = state->pos;
	c = text[pos];
	state->pos = pos + 1;
	if (c == '=' || c == '\0')
		return 0;
	value = Base64Value(c);
	if (value == -1)
		return -1;

	count = state->count;
	if (count == 0) {
		count = 6;
		state->count = 6;
		state->bits = value << 2;
		c = text[pos + 1];
		state->pos = pos + 2;
		if (c == '=' || c == '\0') {
			value = 0;
		} else {
			value = Base64Value(c);
			if (value == -1)
				return -1;
		}
	}
	state->count = count - 2;
	*out = state->bits | (value >> (count - 2));
	state->bits = value << (8 - state->count);
	return 1;
}

/* the whole base64 text into buf: its length, or -1 when it is bad or does not fit */
inline int IniFileAccessor::decodeText(void *buf, SceSize size, const char *text)
{
	SceUChar8 *out = (SceUChar8 *)buf;
	SceUChar8 byte = 0;
	IniFileBase64State state;
	int length = 0;
	int status;

	state.bits = 0;
	state.count = 0;
	state.pos = 0;
	for (status = decodeBase64(&byte, &state, text); status > 0;
	     status = decodeBase64(&byte, &state, text)) {
		if (length >= (int)size)
			return -1;
		*out++ = byte;
		length++;
	}
	if (status < 0)
		return -1;
	return length;
}

int IniFileAccessor::getBinary(const char *section, const char *key, void *buf, SceSize size)
{
	int ret;

	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;
	if (buf == NULL || key == NULL || sce_paf_strlen(key) == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	SceSize textSize = (((int)size + 2) / 3) * 4 + 1;
	char *text = NULL;
	if (m_alloc == NULL || (text = (char *)m_alloc(textSize)) == NULL) {
		if (m_free != NULL)
			m_free(text);
		return SCE_APP_SETTINGS_ERROR_NO_MEMORY;
	}

	ret = m_processor->get(key, text, textSize, 0);
	if (ret != SCE_OK) {
		if (m_free != NULL)
			m_free(text);
		return ret;
	}
	if ((sce_paf_strlen(text) & 3) != 0) {
		if (m_free != NULL)
			m_free(text);
		return SCE_APP_SETTINGS_ERROR_INI_BAD_VALUE;
	}

	if (decodeText(buf, size, text) < 0)
		ret = SCE_APP_SETTINGS_ERROR_INI_BAD_VALUE;
	if (m_free != NULL)
		m_free(text);
	return ret;
}

/* the next six bits of the data, or -1 after the last */
int IniFileAccessor::encodeBase64(IniFileBase64State *state, const SceUChar8 *data, SceSize size)
{
	SceInt32 count = state->count;
	int value;

	if (count == 6) {
		value = state->bits >> 2;
		state->bits = 0;
		state->count = 0;
		return value;
	}
	if (state->pos >= (SceInt32)size) {
		value = -1;
		if (count > 0) {
			value = state->bits >> 2;
			state->bits = 0;
			state->count = 0;
		}
		return value;
	}
	value = data[state->pos] >> count;
	state->count = count + 2;
	value |= state->bits;
	state->bits = data[state->pos] << (8 - state->count);
	state->pos++;
	return value >> 2;
}

static const char s_base64Alphabet[] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/* the data as base64 text, padded with '=': its length, or -1 when it does not fit */
inline int IniFileAccessor::encodeText(char *text, int textLength, const void *data, SceSize size)
{
	char *out = text;
	IniFileBase64State state;
	int length = 0;
	int value;

	state.bits = 0;
	state.count = 0;
	state.pos = 0;
	for (value = encodeBase64(&state, (const SceUChar8 *)data, size); value != -1;
	     value = encodeBase64(&state, (const SceUChar8 *)data, size)) {
		if (length >= textLength)
			return -1;
		*out++ = s_base64Alphabet[(SceUChar8)value];
		length++;
	}
	for (out = text + length; length % 4 != 0; length++) {
		if (length >= textLength)
			return -1;
		*out++ = '=';
	}
	text[length] = '\0';
	return length;
}

int IniFileAccessor::setBinary(const char *section, const char *key, const void *data,
			       SceSize size)
{
	int ret;

	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;
	if (data == NULL || key == NULL || sce_paf_strlen(key) == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;

	int textLength = (((int)size + 2) / 3) * 4;
	char *text = NULL;
	if (m_alloc == NULL || (text = (char *)m_alloc(textLength + 1)) == NULL)
		return SCE_APP_SETTINGS_ERROR_NO_MEMORY;

	if (encodeText(text, textLength, data, size) < 0) {
		if (m_free != NULL)
			m_free(text);
		return SCE_APP_SETTINGS_ERROR_INI_BAD_VALUE;
	}

	ret = m_processor->set(key, text);
	if (m_free != NULL)
		m_free(text);
	return ret;
}

int IniFileAccessor::remove(const char *section, const char *key)
{
	int ret;

	if (m_processor == NULL)
		return SCE_APP_SETTINGS_ERROR_INI_NOT_READY;
	if (key == NULL || sce_paf_strlen(key) == 0)
		return SCE_APP_SETTINGS_ERROR_INVALID_ARGUMENT;
	ret = m_processor->remove(key, 0);
	if (ret != SCE_OK)
		return ret;
	return SCE_OK;
}

/* SceIniFileProcessor's allocator: the accessor's own functions */
void *IniFileAccessor::allocate(SceSize size, void *context)
{
	IniFileAccessor *accessor = (IniFileAccessor *)context;
	void *ptr;

	if (accessor == NULL)
		return NULL;
	ptr = NULL;
	if (accessor->m_alloc != NULL)
		ptr = accessor->m_alloc(size);
	return ptr;
}

void IniFileAccessor::deallocate(void *ptr, void *context)
{
	IniFileAccessor *accessor = (IniFileAccessor *)context;

	if (ptr != NULL && accessor != NULL && accessor->m_free != NULL)
		accessor->m_free(ptr);
}
