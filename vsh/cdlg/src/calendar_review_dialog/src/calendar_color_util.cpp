/*
 * Calendar color ID -> RGBA lookup table (0x810142e4..0x810154dc).
 * 38 entries covering Vita local calendar colors (1..17) and Google Calendar
 * palette colors (1000..1020).
 */
#include "calendar_core_types.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"
#include "cal_core_const.h"

namespace {

struct CalendarColorEntry {
	int64_t colorId;
	paf::math::v4 rgba;
};

static const CalendarColorEntry kCalendarColorTable[38] = {
	{    1, paf::math::v4( 37.0f,  37.0f,  37.0f, 255.0f) / 255.0f },
	{    2, paf::math::v4(150.0f, 150.0f, 152.0f, 255.0f) / 255.0f },
	{    3, paf::math::v4(181.0f, 178.0f, 164.0f, 255.0f) / 255.0f },
	{    4, paf::math::v4(185.0f, 140.0f,  92.0f, 255.0f) / 255.0f },
	{    5, paf::math::v4(  0.0f,  55.0f, 145.0f, 255.0f) / 255.0f },
	{    6, paf::math::v4(  0.0f, 120.0f, 200.0f, 255.0f) / 255.0f },
	{    7, paf::math::v4(208.0f, 127.0f, 179.0f, 255.0f) / 255.0f },
	{    8, paf::math::v4( 61.0f, 183.0f, 154.0f, 255.0f) / 255.0f },
	{    9, paf::math::v4(130.0f, 140.0f, 198.0f, 255.0f) / 255.0f },
	{   10, paf::math::v4(241.0f, 113.0f,  76.0f, 255.0f) / 255.0f },
	{   11, paf::math::v4( 12.0f,  87.0f, 180.0f, 255.0f) / 255.0f },
	{   12, paf::math::v4(208.0f,  46.0f,  29.0f, 255.0f) / 255.0f },
	{   13, paf::math::v4(250.0f,  96.0f, 144.0f, 255.0f) / 255.0f },
	{   14, paf::math::v4(106.0f, 197.0f,  78.0f, 255.0f) / 255.0f },
	{   15, paf::math::v4( 96.0f, 156.0f, 218.0f, 255.0f) / 255.0f },
	{   16, paf::math::v4(252.0f, 136.0f,  60.0f, 255.0f) / 255.0f },
	{   17, paf::math::v4(150.0f,  94.0f, 207.0f, 255.0f) / 255.0f },
	{ 1002, paf::math::v4(255.0f, 106.0f, 239.0f, 255.0f) / 255.0f },
	{ 1003, paf::math::v4(255.0f, 108.0f, 170.0f, 255.0f) / 255.0f },
	{ 1000, paf::math::v4(255.0f,  72.0f,  72.0f, 255.0f) / 255.0f },
	{ 1004, paf::math::v4(255.0f,  76.0f,  72.0f, 255.0f) / 255.0f },
	{ 1005, paf::math::v4(215.0f, 110.0f,  78.0f, 255.0f) / 255.0f },
	{ 1006, paf::math::v4(204.0f, 131.0f,  27.0f, 255.0f) / 255.0f },
	{ 1007, paf::math::v4(255.0f, 134.0f,  36.0f, 255.0f) / 255.0f },
	{ 1008, paf::math::v4(202.0f, 177.0f,   0.0f, 255.0f) / 255.0f },
	{ 1009, paf::math::v4(121.0f, 172.0f,   0.0f, 255.0f) / 255.0f },
	{ 1010, paf::math::v4(112.0f, 199.0f,   0.0f, 255.0f) / 255.0f },
	{ 1011, paf::math::v4(  0.0f, 175.0f,  49.0f, 255.0f) / 255.0f },
	{ 1012, paf::math::v4(  4.0f, 189.0f, 139.0f, 255.0f) / 255.0f },
	{ 1013, paf::math::v4( 76.0f, 159.0f, 224.0f, 255.0f) / 255.0f },
	{ 1014, paf::math::v4( 60.0f, 172.0f, 251.0f, 255.0f) / 255.0f },
	{ 1001, paf::math::v4( 18.0f, 134.0f, 252.0f, 255.0f) / 255.0f },
	{ 1015, paf::math::v4( 67.0f, 113.0f, 229.0f, 255.0f) / 255.0f },
	{ 1016, paf::math::v4(107.0f,  93.0f, 249.0f, 255.0f) / 255.0f },
	{ 1017, paf::math::v4(179.0f,  81.0f, 235.0f, 255.0f) / 255.0f },
	{ 1018, paf::math::v4(223.0f,  66.0f, 166.0f, 255.0f) / 255.0f },
	{ 1019, paf::math::v4(139.0f, 136.0f, 142.0f, 255.0f) / 255.0f },
	{ 1020, paf::math::v4( 86.0f,  82.0f,  78.0f, 255.0f) / 255.0f }
};

} /* anonymous namespace */

/* 0x810142e4 */
paf::math::v4 CalendarGetColorById(int64_t colorId)
{
	for (size_t i = 0; i < 38; ++i) {
		if (kCalendarColorTable[i].colorId == colorId)
			return kCalendarColorTable[i].rgba;
	}
	return paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
}
