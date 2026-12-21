#include "firsttouch_timer.h"
#include "sh_heap.h"

#include <string.h>

extern void wpCharaSetBasePathStorages(const char *soundPath, const char *basePath);

struct CFirstTouchTimerSlotLayout {
	float m_x;
	float m_y;
	float m_z;
	float m_scale;
};

/* 0x8122c934..0x8122c9a4 */
static const CFirstTouchTimerSlotLayout s_timerSlotLayouts[7] = {
	{ -372.0f, 5.0f, 15.0f, 0.8f },
	{ -236.0f, 5.0f, 15.0f, 0.8f },
	{  -58.0f, 5.0f, 15.0f, 0.8f },
	{   78.0f, 5.0f, 15.0f, 0.8f },
	{  223.0f, 5.0f, 46.0f, 0.5f },
	{  308.0f, 5.0f, 46.0f, 0.5f },
	{  393.0f, 5.0f, 46.0f, 0.5f },
};

static const char *const s_timerDigitModels[10] = {
	"md180_num0.irm",
	"md181_num1.irm",
	"md182_num2.irm",
	"md183_num3.irm",
	"md184_num4.irm",
	"md185_num5.irm",
	"md186_num6.irm",
	"md187_num7.irm",
	"md188_num8.irm",
	"md189_num9.irm",
};

/* 0x81036abc */
void CFirstTouchTimer::load()
{
	WpCharaLoadOptions loadParams;
	int i;

	memset(&loadParams, 0, sizeof(loadParams));
	loadParams.m_attrMask = 0xFFFFFFDFu;
	loadParams.m_blendMask = 0xFFFFFBFFu;
	loadParams.m_priority = 2;

	wpCharaSetBasePathStorages("graphics/firsttouch/00_common/", "");

	for (i = 0; i < 10; ++i) {
		m_protoDigits[i].initMenuObject(m_camera);
		m_protoDigits[i].allocateHeapHandle(
			s_timerDigitModels[i],
			reinterpret_cast<unsigned int *>(&loadParams), 1);
		m_protoDigits[i].setPendingModeReset();
	}

	m_dot.initMenuObject(m_camera);
	m_dot.allocateHeapHandle("md190_dot.irm",
				 reinterpret_cast<unsigned int *>(&loadParams), 1);
	m_dot.setPendingModeReset();

	m_colon.initMenuObject(m_camera);
	m_colon.allocateHeapHandle("md191_colon.irm",
				   reinterpret_cast<unsigned int *>(&loadParams), 1);
	m_colon.setPendingModeReset();
}

/* 0x81036bf0 */
void CFirstTouchTimer::init()
{
	CFirstTouchTimerSlotLayout layouts[7];
	int slot;
	int digit;

	memcpy(layouts, s_timerSlotLayouts, sizeof(layouts));

	for (slot = 0; slot < 7; ++slot) {
		for (digit = 0; digit < 10; ++digit) {
			CharaObject &obj = m_digits[slot][digit];
			obj.initMenuObject(m_camera);
			obj.setHeapHandle(m_protoDigits[digit].getHeapId());
			obj.m_position.x = layouts[slot].m_x;
			obj.m_position.y = layouts[slot].m_y;
			obj.m_position.z = layouts[slot].m_z;
			obj.m_scaleX = layouts[slot].m_scale;
			obj.m_scaleY = layouts[slot].m_scale;
			obj.m_scaleZ = layouts[slot].m_scale;
			obj.setPendingModeReset();
		}
	}

	m_dot.m_position.x = 159.0f;
	m_dot.m_position.y = 5.0f;
	m_dot.m_position.z = 83.0f;
	m_dot.m_scaleX = 0.8f;
	m_dot.m_scaleY = 0.8f;
	m_dot.m_scaleZ = 0.8f;
	m_dot.setPendingModeReset();

	m_colon.m_position.x = -147.0f;
	m_colon.m_position.y = 5.0f;
	m_colon.m_position.z = 60.0f;
	m_colon.m_scaleX = 0.8f;
	m_colon.m_scaleY = 0.8f;
	m_colon.m_scaleZ = 0.8f;
	m_colon.setPendingModeReset();

	m_released = 0;
	m_visible = 0;
}

/* 0x81036d2c */
void CFirstTouchTimer::cleanup()
{
	int slot;
	int digit;

	for (slot = 0; slot < 7; ++slot) {
		for (digit = 0; digit < 10; digit += 2) {
			m_digits[slot][digit].cleanup();
			m_digits[slot][digit + 1].cleanup();
		}
	}
	for (digit = 0; digit < 10; digit += 2) {
		m_protoDigits[digit].cleanup();
		m_protoDigits[digit + 1].cleanup();
	}
	m_dot.cleanup();
	m_colon.cleanup();
	m_released = 1;
}

/* 0x81036dbe */
void CFirstTouchTimer::update()
{
	int slot;
	int digit;

	if (m_visible == 0)
		return;
	for (slot = 0; slot < 7; ++slot) {
		for (digit = 0; digit < 10; digit += 2) {
			m_digits[slot][digit].update(0.0f);
			m_digits[slot][digit + 1].update(0.0f);
		}
	}
	m_dot.update(0.0f);
	m_colon.update(0.0f);
}

/* 0x81036e4a */
void CFirstTouchTimer::render()
{
	uint64_t usec;
	uint64_t totalSec;
	uint64_t minutes;
	uint64_t seconds;
	uint8_t vals[10];
	int slot;

	if (m_visible == 0)
		return;
	usec = m_elapsedUsec;
	totalSec = usec / 1000000ULL;
	minutes = totalSec / 60ULL;
	seconds = totalSec % 60ULL;
	vals[0] = static_cast<uint8_t>((minutes / 10ULL) % 10ULL);
	vals[1] = static_cast<uint8_t>(minutes % 10ULL);
	vals[2] = static_cast<uint8_t>((seconds / 10ULL) % 10ULL);
	vals[3] = static_cast<uint8_t>(seconds % 10ULL);
	vals[4] = static_cast<uint8_t>((usec / 100000ULL) % 10ULL);
	vals[5] = static_cast<uint8_t>((usec / 10000ULL) % 10ULL);
	vals[6] = static_cast<uint8_t>((usec / 1000ULL) % 10ULL);
	vals[7] = static_cast<uint8_t>((usec / 100ULL) % 10ULL);
	vals[8] = static_cast<uint8_t>((usec / 10ULL) % 10ULL);
	vals[9] = static_cast<uint8_t>(usec % 10ULL);

	for (slot = 0; slot < 7; ++slot)
		m_digits[slot][vals[slot]].render(0);
	m_dot.render(0);
	m_colon.render(0);
}
