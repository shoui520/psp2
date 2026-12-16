#ifndef MANX_FONT_DATA_H
#define MANX_FONT_DATA_H

#include <stddef.h>

namespace Manx {

enum FontSynthesisHint {
	FontSynthesisNone    = 0,
	FontSynthesisBold    = 1,
	FontSynthesisOblique = 2,
};

namespace FontStream {

typedef void *Handle;

Handle create();
void destroy(Handle handle);
int open(const char *path, Handle handle);
unsigned int size(Handle handle);
int close(Handle handle);
unsigned int seek(unsigned int offset, Handle handle);
int read(void *buffer, unsigned int count, Handle handle);

} // namespace FontStream

int wcscasecmp(const wchar_t *lhs, const wchar_t *rhs, unsigned int n);
const wchar_t *getGenericFamily(const wchar_t *family, unsigned int length);
int getGenericFamilyType(const wchar_t *family, unsigned int length);
int parseStyle(const char *style);
const wchar_t * const *getPlatformFamilyList(const wchar_t *genericFamily, unsigned int length);
const wchar_t *getFontName(const wchar_t *family, unsigned int length, const char *style, FontSynthesisHint &hint);
const char *getFontPath(const wchar_t *fontName, unsigned int length);
const char *getDefaultFontPath();
int getFontData(const char *fontPath, void **addr, unsigned int *size);
double getFontScale(const wchar_t *fontName, unsigned int length);
double getBaselineOffset(const wchar_t *fontName, unsigned int length);

} // namespace Manx

#endif /* MANX_FONT_DATA_H */
