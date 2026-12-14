/*
 * Sony Calendar Core default color palette (38 entries: Vita 1..17 + Google 1000..1020)
 * and boundary date/config string constants (matches 1770B __sti block, e.g. 0x8101f78c).
 */
#ifndef CALENDAR_REVIEW_CAL_CORE_CONST_H
#define CALENDAR_REVIEW_CAL_CORE_CONST_H

#include <stdint.h>
#include <std/string>
#include <datetime/datetime.h>
#include <math/using_vectormath/v4.h>

struct CalendarColorEntry {
	int64_t colorId;
	sce::Vectormath::Simd::Aos::Vector4 rgba;
	int64_t paletteIndex;
};

#ifndef CAL_CORE_CONST_NO_EXTRA_STRS
static const paf::string kCalDefaultBgColorHex("#FFFFFFFF");
#endif
static const paf::datetime::DateTime kCalMinDateTime(1, 1, 1, 0, 0, 0, 0);
static const paf::string kCalMinDateStr("20000101000000");

#ifdef PAF_VECTOR_EXACT_ITERATOR
#define CAL_RGBA_U8(r, g, b) \
	sce::Vectormath::Simd::Aos::divPerElem( \
		sce::Vectormath::Simd::Aos::Vector4((float)(r), (float)(g), (float)(b), 255.0f), \
		sce::Vectormath::Simd::Aos::Vector4(255.0f))
#else
#define CAL_RGBA_U8(r, g, b) \
	sce::Vectormath::Simd::Aos::Vector4( \
		(float)(r) / 255.0f, (float)(g) / 255.0f, (float)(b) / 255.0f, 1.0f)
#endif

static const CalendarColorEntry kCalColorTable[38] = {
	{    1, CAL_RGBA_U8( 37,  37,  37),  0 },
	{    2, CAL_RGBA_U8(150, 150, 152),  1 },
	{    3, CAL_RGBA_U8(181, 178, 164),  2 },
	{    4, CAL_RGBA_U8(185, 140,  92),  3 },
	{    5, CAL_RGBA_U8(  0,  55, 145),  4 },
	{    6, CAL_RGBA_U8(  0, 120, 200),  5 },
	{    7, CAL_RGBA_U8(208, 127, 179),  6 },
	{    8, CAL_RGBA_U8( 61, 183, 154),  7 },
	{    9, CAL_RGBA_U8(130, 140, 198),  8 },
	{   10, CAL_RGBA_U8(241, 113,  76),  9 },
	{   11, CAL_RGBA_U8( 12,  87, 180), 10 },
	{   12, CAL_RGBA_U8(208,  46,  29), 11 },
	{   13, CAL_RGBA_U8(250,  96, 144), 12 },
	{   14, CAL_RGBA_U8(106, 197,  78), 13 },
	{   15, CAL_RGBA_U8( 96, 156, 218), 14 },
	{   16, CAL_RGBA_U8(252, 136,  60), 15 },
	{   17, CAL_RGBA_U8(150,  94, 207), 16 },
	{ 1002, CAL_RGBA_U8(255, 106, 239),  0 },
	{ 1003, CAL_RGBA_U8(255, 108, 170),  1 },
	{ 1000, CAL_RGBA_U8(255,  72,  72),  2 },
	{ 1004, CAL_RGBA_U8(255,  76,  72),  3 },
	{ 1005, CAL_RGBA_U8(215, 110,  78),  4 },
	{ 1006, CAL_RGBA_U8(204, 131,  27),  5 },
	{ 1007, CAL_RGBA_U8(255, 134,  36),  6 },
	{ 1008, CAL_RGBA_U8(202, 177,   0),  7 },
	{ 1009, CAL_RGBA_U8(121, 172,   0),  8 },
	{ 1010, CAL_RGBA_U8(112, 199,   0),  9 },
	{ 1011, CAL_RGBA_U8(  0, 175,  49), 10 },
	{ 1012, CAL_RGBA_U8(  4, 189, 139), 11 },
	{ 1013, CAL_RGBA_U8( 76, 159, 224), 12 },
	{ 1014, CAL_RGBA_U8( 60, 172, 251), 13 },
	{ 1001, CAL_RGBA_U8( 18, 134, 252), 14 },
	{ 1015, CAL_RGBA_U8( 67, 113, 229), 15 },
	{ 1016, CAL_RGBA_U8(107,  93, 249), 16 },
	{ 1017, CAL_RGBA_U8(179,  81, 235), 17 },
	{ 1018, CAL_RGBA_U8(223,  66, 166), 18 },
	{ 1019, CAL_RGBA_U8(139, 136, 142), 19 },
	{ 1020, CAL_RGBA_U8( 86,  82,  78), 20 },
};

#undef CAL_RGBA_U8

#ifndef CAL_CORE_CONST_NO_EXTRA_STRS
static const paf::string kCalEmptyStr("");
static const paf::string kCalMinSupportedVer("min-supported-ver");
static const paf::string kCalBackgroundKey("background");
static const paf::string kCalMaxDateStr("21001231235900");
#endif

#endif /* CALENDAR_REVIEW_CAL_CORE_CONST_H */
