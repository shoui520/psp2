/*
 * The settings core's IniFileAccessor: an INI file, or an INI text kept in the application's
 * safe memory, read and written through SceIniFileProcessor. Strings are stored with \\, \n and
 * \r escaped, binary values as base64.
 */
#ifndef APP_SETTINGS_INIFILE_ACCESSOR_H
#define APP_SETTINGS_INIFILE_ACCESSOR_H

#include <scetypes.h>
#include <vsh/app/common/include/ini_file_processor/ini_file_processor.h>

/* the INI text in safe memory: this header, then the text */
#define INIFILE_SAFE_MEMORY_MAGIC	0x20494E49	/* "INI " */

struct IniFileSafeMemoryHeader {
	SceUInt32 magic;
	SceSize capacity;	/* the area's size, header included */
	SceSize length;		/* the text's length */
	SceUInt32 reserved;
};

/* the base64 coder's state between two characters */
struct IniFileBase64State {
	SceUChar8 bits;		/* the bits of the next output not written yet */
	SceInt32 count;		/* how many of them are valid */
	SceInt32 pos;		/* the next input character */
};

class IniFileAccessor {
public:
	typedef void *(*AllocFunc)(SceSize size);
	typedef void (*FreeFunc)(void *ptr);

	IniFileAccessor(const char *path, AllocFunc alloc, FreeFunc free,
			SceUInt32 safeMemoryOffset, SceSize safeMemorySize);
	~IniFileAccessor();

	bool isExist();
	int create(int flags);
	int open(int flags);
	int flush();
	int close();

	int getInt(const char *section, const char *key, SceInt32 *value);
	int setInt(const char *section, const char *key, SceInt32 value);
	int getString(const char *section, const char *key, char *buf, SceSize size);
	int setString(const char *section, const char *key, const char *value);
	int getBool(const char *section, const char *key, bool *value);
	int setBool(const char *section, const char *key, bool value);
	int getDouble(const char *section, const char *key, double *value);
	int setDouble(const char *section, const char *key, double value);
	int getBinary(const char *section, const char *key, void *buf, SceSize size);
	int setBinary(const char *section, const char *key, const void *data, SceSize size);
	int remove(const char *section, const char *key);

	static void *allocate(SceSize size, void *context);
	static void deallocate(void *ptr, void *context);

	char m_path[256];
	bool m_opened;
	IniFileProcessor *m_processor;
	IniAllocatorOps *m_ops;
	AllocFunc m_alloc;
	FreeFunc m_free;
	SceUInt32 m_safeMemoryOffset;
	SceSize m_safeMemorySize;

private:
	int unescape(const char *src, char *dst, SceSize size);
	int escape(const char *src, char *dst, SceSize size);
	int parseBool(const char *text);
	int decodeBase64(SceUChar8 *out, IniFileBase64State *state, const char *text);
	int encodeBase64(IniFileBase64State *state, const SceUChar8 *data, SceSize size);
	inline int decodeText(void *buf, SceSize size, const char *text);
	inline int encodeText(char *text, int textLength, const void *data, SceSize size);
};

#endif
