#include "ime_ui.h"

#include <framework.h>
#include <graphics/surface/surface.h>
#include <job/job.h>
#include <kernel.h>
#include <math/ngp/v4.h>
#include <memory/heap_allocator.h>
#include <thread/thread.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>

#include "ime_candidate_widget.h"
#include "ime_framework.h"
#include "ime_resource.h"

namespace {

static const ImeButtonLinkEntry s_linksQwertyLower[17] = {
	{ 0x00000071, 0x00000061, 0x00100000 },
	{ 0x00000051, 0x00000041, 0x00100000 },
	{ 0x00000071, 0x00000000, 0x00200070 },
	{ 0x00000051, 0x00000000, 0x00200050 },
	{ 0x00000061, 0x00000000, 0x0020006C },
	{ 0x00000041, 0x00000000, 0x0020004C },
	{ 0x00000070, 0x00000000, 0x00300071 },
	{ 0x00000050, 0x00000000, 0x00300051 },
	{ 0x0000006C, 0x00000000, 0x00300061 },
	{ 0x0000004C, 0x00000000, 0x00300041 },
	{ 0x00010002, 0x00000000, 0x00210001 },
	{ 0x00010001, 0x00000000, 0x00310002 },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00000070, 0x0000006C, 0x00100000 },
	{ 0x00000050, 0x0000004C, 0x00100000 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksQwertyM[13] = {
	{ 0x00000061, 0x00000000, 0x00200070 },
	{ 0x00000041, 0x00000000, 0x00200050 },
	{ 0x00000071, 0x00000000, 0x0020006D },
	{ 0x00000051, 0x00000000, 0x0020004D },
	{ 0x00000070, 0x00000000, 0x00300061 },
	{ 0x00000050, 0x00000000, 0x00300041 },
	{ 0x0000006D, 0x00000000, 0x00300071 },
	{ 0x0000004D, 0x00000000, 0x00300051 },
	{ 0x00010002, 0x00000000, 0x00210001 },
	{ 0x00010001, 0x00000000, 0x00310002 },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksQwertyJp[13] = {
	{ 0x00000061, 0x00000000, 0x002030FC },
	{ 0x00000041, 0x00000000, 0x0020005F },
	{ 0x00000071, 0x00000000, 0x00200070 },
	{ 0x00000051, 0x00000000, 0x00200050 },
	{ 0x00000070, 0x00000000, 0x00300071 },
	{ 0x00000050, 0x00000000, 0x00300051 },
	{ 0x000030FC, 0x00000000, 0x00300061 },
	{ 0x0000005F, 0x00000000, 0x00300041 },
	{ 0x00010002, 0x00000000, 0x00210001 },
	{ 0x00010001, 0x00000000, 0x00310002 },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksQwertyColon[13] = {
	{ 0x00000061, 0x00000000, 0x0020003A },
	{ 0x00000041, 0x00000000, 0x0020003A },
	{ 0x00000071, 0x00000000, 0x00200070 },
	{ 0x00000051, 0x00000000, 0x00200050 },
	{ 0x00000070, 0x00000000, 0x00300071 },
	{ 0x00000050, 0x00000000, 0x00300051 },
	{ 0x0000003A, 0x00000000, 0x00300061 },
	{ 0x0000003A, 0x00000000, 0x00300041 },
	{ 0x00010002, 0x00000000, 0x00210001 },
	{ 0x00010001, 0x00000000, 0x00310002 },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksLatinAccent[17] = {
	{ 0x000000C0, 0x00000000, 0x002000CB },
	{ 0x00000118, 0x00000000, 0x002000D5 },
	{ 0x000000E0, 0x00000000, 0x002000EB },
	{ 0x00000119, 0x00000000, 0x002000F5 },
	{ 0x000000CB, 0x00000000, 0x003000C0 },
	{ 0x000000EB, 0x00000000, 0x003000E0 },
	{ 0x000000D5, 0x00000000, 0x00300118 },
	{ 0x000000F5, 0x00000000, 0x00300119 },
	{ 0x000000D6, 0x00000000, 0x0020017B },
	{ 0x000000F6, 0x00000000, 0x0020017C },
	{ 0x0000017B, 0x00000000, 0x003000D6 },
	{ 0x0000017C, 0x00000000, 0x003000F6 },
	{ 0x0001000A, 0x00010005, 0x00300000 },
	{ 0x00010005, 0x0001000A, 0x00200000 },
	{ 0x00010005, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210005 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksCyrillic[13] = {
	{ 0x00000439, 0x00000000, 0x0020044A },
	{ 0x00000419, 0x00000000, 0x0020042A },
	{ 0x00000451, 0x00000000, 0x0020044D },
	{ 0x00000401, 0x00000000, 0x0020042D },
	{ 0x0000044D, 0x00000000, 0x00300451 },
	{ 0x0000042D, 0x00000000, 0x00300401 },
	{ 0x0000044A, 0x00000000, 0x00300439 },
	{ 0x0000042A, 0x00000000, 0x00300419 },
	{ 0x00010002, 0x00000000, 0x00210001 },
	{ 0x00010001, 0x00000000, 0x00310002 },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksKana10[14] = {
	{ 0x00003000, 0x00000000, 0x00310228 },
	{ 0x00010001, 0x00010201, 0x00000000 },
	{ 0x00003000, 0x00010201, 0x00100000 },
	{ 0x00010201, 0x00000000, 0x0031022A },
	{ 0x00010228, 0x00000000, 0x00203000 },
	{ 0x00010229, 0x00000000, 0x00210201 },
	{ 0x0001022A, 0x00000000, 0x00210201 },
	{ 0x00010001, 0x00000000, 0x0030308C },
	{ 0x00010003, 0x00000000, 0x00100000 },
	{ 0x00010007, 0x00000000, 0x00100000 },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00010006, 0x00000000, 0x00100000 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksQwertyMobile[25] = {
	{ 0x00000020, 0x00000000, 0x0030003F },
	{ 0x0000003F, 0x00000000, 0x00200020 },
	{ 0x0000002D, 0x00000000, 0x00210202 },
	{ 0x0000002C, 0x00000000, 0x00210202 },
	{ 0x00010001, 0x00010202, 0x00000000 },
	{ 0x00000020, 0x00010202, 0x00100000 },
	{ 0x00010202, 0x00000000, 0x0030002C },
	{ 0x00000076, 0x00000000, 0x00100000 },
	{ 0x00000056, 0x00000000, 0x00100000 },
	{ 0x00000077, 0x00000000, 0x00100000 },
	{ 0x00000057, 0x00000000, 0x00100000 },
	{ 0x00000078, 0x00000000, 0x00100000 },
	{ 0x00000058, 0x00000000, 0x00100000 },
	{ 0x00000079, 0x00000000, 0x00100000 },
	{ 0x00000059, 0x00000000, 0x00100000 },
	{ 0x0000007A, 0x00000000, 0x00100000 },
	{ 0x0000005A, 0x00000000, 0x00100000 },
	{ 0x0000002F, 0x00000000, 0x00100000 },
	{ 0x00000040, 0x00000000, 0x00100000 },
	{ 0x00010002, 0x00000000, 0x00210001 },
	{ 0x00010001, 0x00000000, 0x00310002 },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00010006, 0x00000000, 0x00100000 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksHangul2[15] = {
	{ 0x00001166, 0x00001175, 0x00100000 },
	{ 0x00001107, 0x00001106, 0x00100000 },
	{ 0x00001168, 0x00001175, 0x00100000 },
	{ 0x00001108, 0x00001106, 0x00100000 },
	{ 0x00001168, 0x00000000, 0x00301108 },
	{ 0x00001166, 0x00000000, 0x00301107 },
	{ 0x00001107, 0x00000000, 0x00201166 },
	{ 0x00001108, 0x00000000, 0x00201168 },
	{ 0x00001106, 0x00000000, 0x00201175 },
	{ 0x00001175, 0x00000000, 0x00301106 },
	{ 0x00010002, 0x00000000, 0x00210001 },
	{ 0x00010001, 0x00000000, 0x00310002 },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksZhuyin[11] = {
	{ 0x00003105, 0x00000000, 0x00203126 },
	{ 0x00003106, 0x00000000, 0x00203123 },
	{ 0x00003107, 0x00000000, 0x00203124 },
	{ 0x00003108, 0x00000000, 0x00210001 },
	{ 0x00003123, 0x00000000, 0x00303106 },
	{ 0x00003126, 0x00000000, 0x00303105 },
	{ 0x00003124, 0x00000000, 0x00303107 },
	{ 0x00010001, 0x00000000, 0x00303108 },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksCangjie[10] = {
	{ 0x0000624B, 0x00000000, 0x00205FC3 },
	{ 0x00005FC3, 0x00004E2D, 0x00100000 },
	{ 0x000091CD, 0x00000000, 0x00210001 },
	{ 0x000065E5, 0x00000000, 0x00204E2D },
	{ 0x00005FC3, 0x00000000, 0x0030624B },
	{ 0x00004E2D, 0x00000000, 0x003065E5 },
	{ 0x00010001, 0x00000000, 0x003091CD },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksNumber1[8] = {
	{ 0x0000002F, 0x00000000, 0x00300000 },
	{ 0x00000040, 0x00000000, 0x00300000 },
	{ 0x0000FF0F, 0x00000000, 0x00300000 },
	{ 0x0000FF20, 0x00000000, 0x00300000 },
	{ 0x00010001, 0x00000000, 0x00300000 },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksNumber2[9] = {
	{ 0x0000002D, 0x00000000, 0x00300031 },
	{ 0x00000036, 0x00000000, 0x00300034 },
	{ 0x00010001, 0x00000000, 0x00300037 },
	{ 0x00000031, 0x00000000, 0x0020002D },
	{ 0x00000034, 0x00000000, 0x00200036 },
	{ 0x00000037, 0x00000000, 0x00210001 },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksNumber3[9] = {
	{ 0x0000002D, 0x00000000, 0x00300031 },
	{ 0x0000002B, 0x00000000, 0x00300034 },
	{ 0x00010001, 0x00000000, 0x00300037 },
	{ 0x00000031, 0x00000000, 0x0020002D },
	{ 0x00000034, 0x00000000, 0x0020002B },
	{ 0x00000037, 0x00000000, 0x00210001 },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksNumber4[9] = {
	{ 0x00000033, 0x00000000, 0x00300031 },
	{ 0x00000036, 0x00000000, 0x00300034 },
	{ 0x00000039, 0x00000000, 0x00300037 },
	{ 0x00000031, 0x00000000, 0x00200033 },
	{ 0x00000034, 0x00000000, 0x00200036 },
	{ 0x00000037, 0x00000000, 0x00200039 },
	{ 0x00010006, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210006 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const ImeButtonLinkEntry s_linksPinPad[12] = {
	{ 0x00000031, 0x00000000, 0x00000000 },
	{ 0x00000032, 0x00000000, 0x00000000 },
	{ 0x00000033, 0x00000000, 0x00000000 },
	{ 0x00000033, 0x00000000, 0x00300031 },
	{ 0x00000036, 0x00000000, 0x00300034 },
	{ 0x00000039, 0x00000000, 0x00300037 },
	{ 0x00000031, 0x00000000, 0x00200033 },
	{ 0x00000034, 0x00000000, 0x00200036 },
	{ 0x00000037, 0x00000000, 0x00200039 },
	{ 0x00010001, 0x00000000, 0x00310003 },
	{ 0x00010003, 0x00000000, 0x00210001 },
	{ 0x00000000, 0x00000000, 0x00000000 },
};

static const SceUInt32 s_rowEndsQwerty[21] = {
	0x71, 0x77, 0x65, 0x72, 0x74, 0x79, 0x75, 0x69, 0x6F, 0x70,
	0x51, 0x57, 0x45, 0x52, 0x54, 0x59, 0x55, 0x49, 0x4F, 0x50, 0,
};

static const SceUInt32 s_rowEndsQwertz[21] = {
	0x71, 0x77, 0x65, 0x72, 0x74, 0x7A, 0x75, 0x69, 0x6F, 0x70,
	0x51, 0x57, 0x45, 0x52, 0x54, 0x5A, 0x55, 0x49, 0x4F, 0x50, 0,
};

static const SceUInt32 s_rowEndsAzerty[21] = {
	0x61, 0x7A, 0x65, 0x72, 0x74, 0x79, 0x75, 0x69, 0x6F, 0x70,
	0x41, 0x5A, 0x45, 0x52, 0x54, 0x59, 0x55, 0x49, 0x4F, 0x50, 0,
};

static const SceUInt32 s_rowEndsLatinAccent[29] = {
	0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0x104, 0xC6, 0xC7, 0x106,
	0xC8, 0xC9, 0xCA, 0xCB, 0xE0, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5,
	0x105, 0xE6, 0xE7, 0x107, 0xE8, 0xE9, 0xEA, 0xEB, 0,
};

static const SceUInt32 s_rowEndsCyrillic[25] = {
	0x419, 0x426, 0x423, 0x41A, 0x415, 0x41D, 0x413, 0x428, 0x429, 0x417, 0x425, 0x42A,
	0x439, 0x446, 0x443, 0x43A, 0x435, 0x43D, 0x433, 0x448, 0x449, 0x437, 0x445, 0x44A,
	0,
};

static const SceUInt32 s_rowEndsKana10[13] = {
	0x3000, 0x3042, 0x304B, 0x3055, 0x305F, 0x306A, 0x306F, 0x307E, 0x3084, 0x3089,
	0x308F, 0x10228, 0,
};

static const SceUInt32 s_rowEndsQwertyMobile[18] = {
	0x20, 0x67, 0x66, 0x65, 0x64, 0x63, 0x62, 0x61, 0x21, 0x3F,
	0x47, 0x46, 0x45, 0x44, 0x43, 0x42, 0x41, 0,
};

static const SceUInt32 s_rowEndsHangul[18] = {
	0x1108, 0x110D, 0x1104, 0x1101, 0x110A, 0x116D, 0x1167, 0x1163, 0x1164, 0x1168,
	0x1107, 0x110C, 0x1103, 0x1100, 0x1109, 0x1162, 0x1166, 0,
};

static const SceUInt32 s_rowEndsZhuyin[12] = {
	0x3105, 0x3109, 0x02C7, 0x02CB, 0x3113, 0x02CA, 0x02D9, 0x311A, 0x311E, 0x3122,
	0x3126, 0,
};

static const SceUInt32 s_rowEndsCangjie[11] = {
	0x624B, 0x7530, 0x6C34, 0x53E3, 0x5EFF, 0x535C, 0x5C71, 0x6208, 0x4EBA, 0x5FC3, 0,
};

static const SceUInt32 s_rowEndsNumPadFull[11] = {
	0x37, 0x38, 0x39, 0x2D, 0x2F, 0xFF17, 0xFF18, 0xFF19, 0xFF0D, 0xFF0F, 0,
};

static const SceUInt32 s_rowEndsDigitsComma[5] = { 0x31, 0x32, 0x33, 0x2C, 0 };
static const SceUInt32 s_rowEndsDigitsSemi[5] = { 0x31, 0x32, 0x33, 0x3B, 0 };
static const SceUInt32 s_rowEndsDigitsDash1[5] = { 0x31, 0x32, 0x33, 0x2D, 0 };
static const SceUInt32 s_rowEndsDigitsDash2[5] = { 0x31, 0x32, 0x33, 0x2D, 0 };

class ImeTexturePrefetchJob : public paf::job::JobItem {
public:
	ImeTexturePrefetchJob(const ImeKeyDesc *keys, uint32_t count)
		: paf::job::JobItem("SceImeTexturePrefetchJob", NULL),
		  m_cancelMutex("SceImeTexturePrefetchJobCancel", false),
		  m_keys(keys),
		  m_count(count)
	{
	}

	virtual ~ImeTexturePrefetchJob()
	{
	}

	virtual void Cancel()
	{
		m_cancelMutex.Lock();
		paf::job::JobItem::Cancel();
		m_cancelMutex.Unlock();
	}

	virtual int Run()
	{
		ImeResource *res = ImeResource::GetInstance();
		for (uint32_t i = 0; i < m_count; ++i) {
			m_cancelMutex.Lock();
			if (IsCanceled()) {
				m_cancelMutex.Unlock();
				break;
			}
			res->GetTexture(m_keys[i].bgTexId);
			m_cancelMutex.Unlock();
		}
		return 0;
	}

	virtual void Finish(int result)
	{
		(void)result;
	}

	paf::thread::Mutex m_cancelMutex;
	const ImeKeyDesc *m_keys;
	uint32_t m_count;
};

struct ImeTouchPortState {
	int32_t x;
	int32_t y;
	SceUInt32 buttonCode;
	bool active;
};

class ImeTouchTracker {
public:
	ImeTouchTracker() : m_lastTapTime(0), m_doubleTapActive(false)
	{
		m_ports[0].active = true;
		m_ports[0].buttonCode = 0;
		m_ports[1].active = true;
		m_ports[1].buttonCode = 0;
	}

	~ImeTouchTracker()
	{
	}

	void ResetPorts()
	{
		m_ports[0].x = 0;
		m_ports[0].y = 0;
		m_ports[0].buttonCode = 0;
		m_ports[0].active = true;
		m_ports[1].x = 0;
		m_ports[1].y = 0;
		m_ports[1].buttonCode = 0;
		m_ports[1].active = true;
		m_doubleTapActive = false;
		m_lastTapTime = 0;
		m_repeatCount = 0;
	}

	void DispatchPress(ImeUnitEventListener *listener, const ImeTouchInputEvent *ev,
			   SceUInt32 code, uint8_t soundEnabled);

	void HandleTouchEvent(ImeUnitEventListener *listener, const ImeTouchInputEvent *ev)
	{
		if (g_activePanel == NULL)
			return;

		ImeTouchPortState *portState = &m_ports[ev->port];
		switch (ev->type) {
		case 0x1000B:
			if (portState->active) {
				SceUInt32 code = ImeFindButtonAtPoint(
					g_activePanel, static_cast<float>(ev->x),
					static_cast<float>(ev->y));
				if (code != 0) {
					ImeButton *btn = ImeFindPanelButton(
						g_activePanel, static_cast<int>(code));
					SceUInt64 now = sceKernelGetProcessTimeWide();
					SceUInt64 elapsed = now - m_lastTapTime;
					if (elapsed < 300000ULL && code == m_lastTapCode &&
					    ((btn->m_desc.flags >> 16) & 2U) != 0) {
						m_doubleTapActive = true;
						ImeUnitEvent dblEv;
						dblEv.type = code;
						dblEv.code = 0;
						dblEv.mode = 5;
						dblEv.option = 0;
						dblEv.state = 0;
						dblEv.flags = 0;
						listener->PushUnitEvent(&dblEv);
						portState->buttonCode = 0;
					} else {
						DispatchPress(listener, ev, code, 1);
						m_lastTapCode = code;
					}
					m_lastTapTime = now;
					portState->x = ev->x;
					portState->y = ev->y;
				}
			}
			break;

		case 0x1000C:
			if (portState->active) {
				SceUInt32 code = ImeFindButtonAtPoint(
					g_activePanel, static_cast<float>(ev->x),
					static_cast<float>(ev->y));
				if (code != 0) {
					if (m_doubleTapActive) {
						m_doubleTapActive = false;
					} else {
						ImeUnitEvent relEv;
						relEv.type = code;
						relEv.code = 0;
						relEv.mode = 2;
						relEv.option = 0;
						relEv.state = 0;
						relEv.flags = 0;
						listener->PushUnitEvent(&relEv);
						portState->buttonCode = 0;
					}
				}
			} else {
				portState->active = true;
			}
			break;

		case 0x1000D:
			if (portState->active) {
				SceUInt32 code = ImeFindButtonAtPoint(
					g_activePanel, static_cast<float>(ev->x),
					static_cast<float>(ev->y));
				if (code != 0) {
					if (!m_doubleTapActive) {
						if (portState->buttonCode == code) {
							ImeButton *btn = ImeFindPanelButton(
								g_activePanel,
								static_cast<int>(code));
							if (((btn->m_desc.flags >> 16) & 4U) != 0) {
								if (portState->buttonCode == 0)
									portState->buttonCode = code;
								if (sceKernelGetProcessTimeWide() - m_holdTimer > 40000ULL) {
									if (m_repeatCount > 10) {
										ImeUnitEvent repEv;
										repEv.type = code;
										repEv.code = 0;
										repEv.mode = 1;
										repEv.option = 0;
										repEv.state = 0;
										repEv.flags = 1;
										listener->PushUnitEvent(&repEv);
									}
									++m_repeatCount;
									m_holdTimer = sceKernelGetProcessTimeWide();
								}
							}
						} else {
							ImeButton *prevBtn = ImeFindPanelButton(
								g_activePanel,
								static_cast<int>(portState->buttonCode));
							if (prevBtn != NULL) {
								ImeUnitEvent cancelEv;
								cancelEv.type = prevBtn->m_desc.keyCode;
								cancelEv.code = 0;
								cancelEv.mode = 4;
								cancelEv.option = 0;
								cancelEv.state = 0;
								cancelEv.flags = 0;
								listener->PushUnitEvent(&cancelEv);
							}
							portState->buttonCode = 0;
							DispatchPress(listener, ev, code, 0);
						}
					}
				} else {
					ImeButton *prevBtn = ImeFindPanelButton(
						g_activePanel,
						static_cast<int>(portState->buttonCode));
					if (prevBtn != NULL) {
						ImeUnitEvent cancelEv;
						cancelEv.type = prevBtn->m_desc.keyCode;
						cancelEv.code = 0;
						cancelEv.mode = 4;
						cancelEv.option = 0;
						cancelEv.state = 0;
						cancelEv.flags = 0;
						listener->PushUnitEvent(&cancelEv);
					}
					portState->buttonCode = 0;
				}
			}
			break;

		case 0x1000F:
		case 0x10010:
			if (portState->active) {
				ImeCandidateView *cand = ImeCandidateView::GetInstance();
				cand->HideKeyPreview();
				ImeButton *prevBtn = ImeFindPanelButton(
					g_activePanel,
					static_cast<int>(portState->buttonCode));
				if (prevBtn != NULL) {
					ImeUnitEvent cancelEv;
					cancelEv.type = prevBtn->m_desc.keyCode;
					cancelEv.code = 0;
					cancelEv.mode = 4;
					cancelEv.option = 0;
					cancelEv.state = 0;
					cancelEv.flags = 0;
					listener->PushUnitEvent(&cancelEv);
				}
				portState->buttonCode = 0;
			} else {
				portState->active = true;
			}
			m_doubleTapActive = false;
			break;

		default:
			break;
		}
	}

	SceUInt64 m_lastTapTime;
	bool m_doubleTapActive;
	SceUInt32 m_lastTapCode;
	SceUInt64 m_holdTimer;
	uint32_t m_repeatCount;
	ImeTouchPortState m_ports[2];
};

static ImeTouchTracker s_touchTracker;

static paf::ui::EventCBListener *NewPanelEventCB(paf::ui::HandlerCB cb, void *userdata)
{
	paf::ui::EventCBListener *listener = new paf::ui::EventCBListener(cb, userdata);
	if (listener != NULL)
		listener->m_autodelete = true;
	return listener;
}

static void CandidateExpandCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			      void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	ImeCandidateView::GetInstance()->ClearCandidateSelection();
}

static void FocusLeftEdgeKeyCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata)
{
	(void)type;
	(void)self;
	if (userdata != NULL && static_cast<uint8_t>(e->m_data[0]) == 3) {
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(userdata);
		w->SetFocus(static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
	}
}

static void FocusRightEdgeKeyCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata)
{
	(void)type;
	(void)self;
	if (userdata != NULL && static_cast<uint8_t>(e->m_data[0]) == 4) {
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(userdata);
		w->SetFocus(static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
	}
}

static void HeaderToggleButtonCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata)
{
	(void)type;
	(void)self;
	if (userdata != NULL && static_cast<uint8_t>(e->m_data[0]) == 4)
		ImeCandidateView::GetInstance()->HasCandidateSelection();
}

static void FocusDownSpaceCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			     void *userdata)
{
	(void)type;
	(void)self;
	(void)userdata;
	ImeCandidateView *cand = ImeGetCandidateView();
	if (static_cast<uint8_t>(e->m_data[0]) == 1 && cand->GetAnimState() == 0) {
		ImeFramework *fw = ImeGetFramework();
		if (fw != NULL)
			fw->SendUnitInitEvents(0x10003);
	}
}

static int SignExtend20(uint32_t v)
{
	uint32_t low = v & 0xFFFFFU;
	return static_cast<int>((low ^ 0x80000U) - 0x80000U);
}

static void SetupPanelLinksAndListeners(ImeUnitPanel *panel)
{
	const ImeButtonLinkEntry *links = NULL;
	const SceUInt32 *rowEnds = NULL;

	switch (panel->m_layoutId) {
	case 0:
		links = s_linksQwertyLower;
		rowEnds = s_rowEndsQwerty;
		break;
	case 1:
		links = s_linksQwertyLower;
		rowEnds = s_rowEndsQwertz;
		break;
	case 2:
		links = s_linksQwertyM;
		rowEnds = s_rowEndsAzerty;
		break;
	case 3:
		links = s_linksCyrillic;
		rowEnds = s_rowEndsCyrillic;
		break;
	case 4:
		links = s_linksQwertyJp;
		rowEnds = s_rowEndsQwerty;
		break;
	case 5:
		links = s_linksKana10;
		rowEnds = s_rowEndsKana10;
		break;
	case 6:
		links = s_linksQwertyMobile;
		rowEnds = s_rowEndsQwertyMobile;
		break;
	case 7:
		links = s_linksHangul2;
		rowEnds = s_rowEndsHangul;
		break;
	case 8:
		links = s_linksQwertyColon;
		rowEnds = s_rowEndsQwerty;
		break;
	case 9:
		links = s_linksZhuyin;
		rowEnds = s_rowEndsZhuyin;
		break;
	case 10:
		links = s_linksCangjie;
		rowEnds = s_rowEndsCangjie;
		break;
	case 11:
		links = s_linksLatinAccent;
		rowEnds = s_rowEndsLatinAccent;
		break;
	case 12:
		links = s_linksNumber1;
		rowEnds = s_rowEndsNumPadFull;
		break;
	case 13:
		links = s_linksNumber2;
		rowEnds = s_rowEndsDigitsDash1;
		break;
	case 14:
		links = s_linksNumber4;
		rowEnds = s_rowEndsDigitsComma;
		break;
	case 15:
		links = s_linksNumber3;
		rowEnds = s_rowEndsDigitsDash2;
		break;
	case 16:
		links = s_linksPinPad;
		rowEnds = s_rowEndsDigitsSemi;
		break;
	case 17:
		links = NULL;
		rowEnds = NULL;
		break;
	default:
		return;
	}

	if (links != NULL) {
		for (const ImeButtonLinkEntry *it = links;
		     SignExtend20(it->code) != 0; ++it) {
			ImeButton *btn = ImeFindPanelButton(panel, SignExtend20(it->code));
			if (btn == NULL)
				continue;

			uint32_t linkSpec = it->linkSpec;
			uint32_t navDir = (linkSpec >> 20) & 0xFU;
			if (navDir != 0) {
				paf::ui::Widget *target = btn;
				if (SignExtend20(it->altCode) != 0)
					target = ImeFindPanelButton(panel,
								    SignExtend20(it->altCode));
				btn->SetFocusDirectionWidget(static_cast<int32_t>(navDir), target);
			}

			int targetCode = SignExtend20(linkSpec);
			if (targetCode != 0) {
				uint32_t edgeMode = linkSpec & 0xF00000U;
				ImeButton *edgeTarget = ImeFindPanelButton(panel, targetCode);
				if (edgeMode == 0x200000U) {
					btn->AddEventListener(
						0x10001,
						NewPanelEventCB(FocusLeftEdgeKeyCB, edgeTarget),
						false);
				} else if (edgeMode == 0x300000U) {
					btn->AddEventListener(
						0x10001,
						NewPanelEventCB(FocusRightEdgeKeyCB, edgeTarget),
						false);
				}
			}
		}

		switch (panel->m_layoutId) {
		case 5: {
			ImeButton *btn = ImeFindPanelButton(panel, 0x20);
			if (btn != NULL) {
				btn->AddEventListener(0x40005,
						      NewPanelEventCB(CandidateExpandCB, panel),
						      false);
			}
			break;
		}
		case 6: {
			ImeButton *btn = ImeFindPanelButton(panel, 0x20);
			if (btn != NULL) {
				btn->AddEventListener(0x40005,
						      NewPanelEventCB(CandidateExpandCB, panel),
						      false);
			}
			if (ImeFindPanelButton(panel, 0x10202) == NULL) {
				ImeButton *enterBtn = ImeFindPanelButton(panel, 0x10004);
				if (enterBtn != NULL)
					enterBtn->SetFocusDirectionWidget(3, enterBtn);
				ImeButton *spaceBtn = ImeFindPanelButton(panel, 0x20);
				if (spaceBtn != NULL)
					spaceBtn->SetFocusDirectionWidget(1, enterBtn);
				ImeButton *bkspBtn = ImeFindPanelButton(panel, 0x10001);
				if (bkspBtn != NULL)
					bkspBtn->SetFocusDirectionWidget(0, enterBtn);
			}
			break;
		}
		case 12: {
			ImeButton *slashBtn = ImeFindPanelButton(panel, 0x2F);
			if (slashBtn != NULL) {
				slashBtn->AddEventListener(
					0x40005, NewPanelEventCB(CandidateExpandCB, panel), false);
			}
			ImeButton *fwSlashBtn = ImeFindPanelButton(panel, 0xFF0F);
			if (fwSlashBtn != NULL) {
				fwSlashBtn->AddEventListener(
					0x40005, NewPanelEventCB(CandidateExpandCB, panel), false);
			}
			if (ImeFindPanelButton(panel, 0x10600) == NULL) {
				ImeButton *okBtn = ImeFindPanelButton(panel, 0x10007);
				if (okBtn != NULL) {
					okBtn->SetFocusDirectionWidget(
						3, ImeFindPanelButton(panel, 0x20));
				}

				ImeButton *slashKey = ImeFindPanelButton(panel, 0x2F);
				if (slashKey == NULL)
					slashKey = ImeFindPanelButton(panel, 0xFF0F);
				if (slashKey != NULL) {
					slashKey->AddEventListener(
						0x10001,
						NewPanelEventCB(HeaderToggleButtonCB, slashKey),
						false);
					slashKey->m_keycode = slashKey->m_desc.keyCode;
				}

				ImeButton *atKey = ImeFindPanelButton(panel, 0x40);
				if (atKey == NULL)
					atKey = ImeFindPanelButton(panel, 0xFF20);
				if (atKey != NULL) {
					atKey->AddEventListener(
						0x10001,
						NewPanelEventCB(HeaderToggleButtonCB, atKey),
						false);
					atKey->m_keycode = atKey->m_desc.keyCode;
				}

				ImeButton *bkspKey = ImeFindPanelButton(panel, 0x10001);
				if (bkspKey != NULL) {
					bkspKey->AddEventListener(
						0x10001,
						NewPanelEventCB(HeaderToggleButtonCB, bkspKey),
						false);
					bkspKey->m_keycode = bkspKey->m_desc.keyCode;
				}
			}
			break;
		}
		default:
			break;
		}
	}

	if (rowEnds != NULL) {
		for (const SceUInt32 *it = rowEnds; *it != 0; ++it) {
			ImeButton *btn = ImeFindPanelButton(panel, static_cast<int>(*it));
			if (btn != NULL) {
				btn->AddEventListener(0x10001,
						      NewPanelEventCB(FocusDownSpaceCB, panel),
						      false);
			}
		}
	}
}

static int SelectBestFocusButton(ImeUnitPanel *panel)
{
	if (panel->m_rootWidget == NULL)
		return 0;

	int found = 0;
	int32_t count = static_cast<int32_t>(panel->m_rootWidget->m_children.size());
	for (int32_t i = 0; i < count; ++i) {
		paf::ui::Widget *child = panel->m_rootWidget->GetChild(i);
		if (child != NULL && child->IsInherit(ImeButton::TypeName())) {
			ImeButton *btn = static_cast<ImeButton *>(child);
			int score = btn->ScoreInitialFocusButton();
			if (g_bestFocusScore > score) {
				g_bestFocusScore = score;
				btn->SetFocus(
					static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
				found = 1;
			}
		}
	}

	if (panel->m_nextPanel != NULL) {
		if (found != 0)
			return 0;
		found = SelectBestFocusButton(panel->m_nextPanel);
		if (found == 1)
			return 1;
	}

	if (found == 0) {
		paf::ui::Widget *firstChild = panel->m_rootWidget->GetChild(0);
		if (firstChild != NULL && firstChild->IsInherit(ImeButton::TypeName())) {
			firstChild->SetFocus(
				static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
			return 1;
		}
	}
	return 0;
}

} // namespace

ImeUnitPanel *g_activePanel = NULL;

void ImeTextureLoadJob::Cancel()
{
	m_cancelMutex.Lock();
	paf::job::JobItem::Cancel();
	m_cancelMutex.Unlock();
}

int ImeTextureLoadJob::Run()
{
	for (paf::list<ImeButton *>::iterator it = m_pending.begin();
	     it != m_pending.end(); ++it) {
		m_cancelMutex.Lock();
		if (IsCanceled()) {
			m_cancelMutex.Unlock();
			break;
		}
		ImeButton *btn = *it;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			ImeResource::GetInstance()->GetTexture(btn->m_desc.bgTexId);
		btn->m_deferredSurface = surf;

		m_readyMutex.Lock();
		m_ready.push_back(btn);
		m_readyMutex.Unlock();
		m_cancelMutex.Unlock();
	}
	return 0;
}

void ImeTextureLoadJob::Finish(int result)
{
	(void)result;
	if (IsCanceled())
		return;
	m_pending.clear();
	for (paf::list<ImeButton *>::iterator it = m_ready.begin();
	     it != m_ready.end();) {
		m_readyMutex.Lock();
		ImeButton *btn = *it;
		it = m_ready.erase(it);
		btn->ApplyDeferredTexture(true);
		m_readyMutex.Unlock();
	}
}

void ImeButtonEventHandler(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			   void *userdata)
{
	(void)self;
	ImeButton *btn = static_cast<ImeButton *>(userdata);
	if (btn == NULL)
		return;

	uint32_t keycode = btn->m_desc.keyCode;
	int repeatState = (ImeGetFramework()->QueryState(6) != 0) ? 28 : 27;
	if (static_cast<uint8_t>(e->m_data[0]) == repeatState && type != 0x10000008) {
		ImeUnitEventListener *listener =
			static_cast<ImeUnitEventListener *>(ImeGetFramework()->m_currentUnit);
		if (listener != NULL) {
			g_lastFocusBoxCenter = btn->GetHitBoxCenter();
			g_lastFocusBoxSize = btn->GetHitBoxSize(0);
			g_focusTargetKeyCode = keycode;

			bool hasSound = (static_cast<int8_t>(btn->m_desc.flags >> 24) != -1);
			ImeUnitEvent unitEv;
			unitEv.type = keycode;
			unitEv.code = 0;
			unitEv.mode = 1;
			unitEv.option = 0;
			unitEv.state = 1;
			unitEv.flags = hasSound ? 1 : 0;
			listener->PushUnitEvent(&unitEv);

			unitEv.mode = 2;
			listener->PushUnitEvent(&unitEv);
		}
	}
}

void ImeResetTouchHitTracking()
{
	g_lastFocusBoxCenter = paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	g_lastFocusBoxSize = paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
}

void ImeFlushActiveTouchTrackers()
{
	s_touchTracker.ResetPorts();
}

void ImeTouchTracker::DispatchPress(ImeUnitEventListener *listener, const ImeTouchInputEvent *ev,
				    SceUInt32 code, uint8_t soundEnabled)
{
	m_holdTimer = sceKernelGetProcessTimeWide();
	m_repeatCount = 0;
	m_ports[ev->port].buttonCode = code;

	uint32_t otherPort = (ev->port == 0) ? 1U : 0U;
	ImeButton *otherBtn = ImeFindPanelButton(
		g_activePanel, static_cast<int>(m_ports[otherPort].buttonCode));
	if (otherBtn != NULL && m_ports[otherPort].active &&
	    (otherBtn->m_desc.flags & 0xF000U) == 0x1000U) {
		ImeUnitEvent releaseEv;
		releaseEv.type = m_ports[otherPort].buttonCode;
		releaseEv.code = 0;
		releaseEv.mode = 2;
		releaseEv.option = 0;
		releaseEv.state = 0;
		releaseEv.flags = 0;
		listener->PushUnitEvent(&releaseEv);
		m_ports[otherPort].active = false;
		m_ports[otherPort].buttonCode = 0;
	}

	ImeUnitEvent pressEv;
	pressEv.type = code;
	pressEv.code = 0;
	pressEv.mode = 1;
	pressEv.option = 0;
	pressEv.state = 0;
	pressEv.flags = soundEnabled;
	listener->PushUnitEvent(&pressEv);
}

void ImeDispatchTouchEvent(ImeUnitEventListener *listener, const ImeTouchInputEvent *ev)
{
	s_touchTracker.HandleTouchEvent(listener, ev);
}

void ImeFlushPanelQueue(ImeUnitPanel *panel)
{
	if (panel->m_loadJob.get() != NULL) {
		ImeTextureLoadJob *job = panel->m_loadJob.get();
		for (paf::list<ImeButton *>::iterator it = job->m_ready.begin();
		     it != job->m_ready.end();) {
			job->m_readyMutex.Lock();
			ImeButton *btn = *it;
			it = job->m_ready.erase(it);
			btn->ApplyDeferredTexture(true);
			job->m_readyMutex.Unlock();
		}
	}
	if (panel->m_nextPanel != NULL)
		ImeFlushPanelQueue(panel->m_nextPanel);
}

void ImePrefetchPanelTextures(ImeUnitPanel *panel, paf::job::JobQueue *queue)
{
	ImeTexturePrefetchJob *job = new (ImeGetHeap()) ImeTexturePrefetchJob(
		panel->m_keys, panel->m_keyCount);
	paf::common::SharedPtr<paf::job::JobItem> sp(job);
	queue->Enqueue(sp);
}

void ImeBuildPanelTree(ImeUnitPanel *panel, bool focusAssigned)
{
	ImeCandidateView *cand = ImeCandidateView::GetInstance();
	paf::ui::Widget *rootWidget = new (ImeGetHeap()) paf::ui::Widget(
		panel->m_parentWidget, static_cast<paf::ui::Widget::CreateParam *>(NULL));
	panel->m_rootWidget = rootWidget;

	ImeTextureLoadJob *loadJob = new (ImeGetHeap()) ImeTextureLoadJob();

	if (!focusAssigned)
		g_bestFocusScore = 0x7FFFFFFE;

	for (uint16_t i = 0; i < panel->m_keyCount; ++i) {
		const ImeKeyDesc &src = panel->m_keys[i];
		paf::ui::Widget *created = NULL;
		if (panel->m_filter != NULL) {
			ImeKeyDesc filtered;
			if (panel->m_filter->FilterKey(&filtered, &src))
				created = ImeCreateKeyWidget(panel->m_rootWidget, &filtered,
							     panel->m_keyHandler, loadJob);
			else
				continue;
		} else {
			created = ImeCreateKeyWidget(panel->m_rootWidget, &src,
						     panel->m_keyHandler, loadJob);
		}

		if (created != NULL) {
			if (created->m_focused)
				focusAssigned = true;
			created->m_hit_detect_mode = 2;
			created->m_hit_detect_b_mode = 2;
		}

		paf::ui::Widget *child = panel->m_rootWidget->GetChild(i);
		if (child != NULL && child->IsInherit(ImeButton::TypeName())) {
			ImeButton *btn = static_cast<ImeButton *>(child);
			for (int p = 0; p < 2; ++p) {
				if (btn->m_desc.keyCode == s_touchTracker.m_ports[p].buttonCode)
					btn->SetPressedVisual(true);
			}
		}
	}

	if (panel->m_nextPanel != NULL) {
		ImeBuildPanelTree(panel->m_nextPanel, focusAssigned);
		focusAssigned = true;
	}

	SetupPanelLinksAndListeners(panel);

	if (!focusAssigned) {
		ImeButton *defBtn = ImeFindPanelButton(panel, 0x10003);
		if (defBtn != NULL) {
			defBtn->SetFocus(
				static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
			focusAssigned = true;
		}
	}

	if (loadJob != NULL && loadJob->m_pendingCount >= 4) {
		paf::common::SharedPtr<ImeTextureLoadJob> sp(loadJob);
		panel->m_loadJob = sp;
		paf::job::JobQueue *jq = cand->GetPredictionJobQueue();
		paf::common::SharedPtr<paf::job::JobItem> jobSp(sp);
		jq->Enqueue(jobSp);
	} else {
		int32_t childCount = static_cast<int32_t>(panel->m_rootWidget->m_children.size());
		for (int32_t i = 0; i < childCount; ++i) {
			paf::ui::Widget *child = panel->m_rootWidget->GetChild(i);
			if (child != NULL && child->IsInherit(ImeButton::TypeName())) {
				ImeButton *btn = static_cast<ImeButton *>(child);
				btn->m_deferredSurface =
					ImeResource::GetInstance()->GetTexture(btn->m_desc.bgTexId);
				btn->ApplyDeferredTexture(false);
			}
		}
		if (loadJob != NULL)
			delete loadJob;
	}

	ImeSetAbortEventLoop(true);
}

void ImeDestroyPanelWidgets(ImeUnitPanel *panel)
{
	if (panel->m_loadJob.get() != NULL)
		panel->m_loadJob->Cancel();
	panel->m_loadJob.reset();
	if (panel->m_rootWidget != NULL) {
		panel->m_rootWidget->DestroyWidget();
		panel->m_rootWidget = NULL;
	}
	if (panel->m_nextPanel != NULL)
		ImeDestroyPanelWidgets(panel->m_nextPanel);
}

void ImeSetPanelKeyFilter(ImeUnitPanel *panel, ImeKeyFilter *filter)
{
	panel->m_filter = filter;
	if (panel->m_nextPanel != NULL)
		ImeSetPanelKeyFilter(panel->m_nextPanel, filter);
}

void ImeSetPanelButtonTex(ImeUnitPanel *panel, int keyCode,
			  const paf::intrusive_ptr<paf::graph::Surface> &surf)
{
	ImeButton *btn = ImeFindPanelButton(panel, keyCode);
	if (btn != NULL) {
		btn->SetTexture(surf, 2, 0);
	} else if (panel->m_nextPanel != NULL) {
		ImeSetPanelButtonTex(panel->m_nextPanel, keyCode, surf);
	}
}

void ImeSetPanelButtonTexId(ImeUnitPanel *panel, int keyCode, uint32_t texId)
{
	ImeButton *btn = ImeFindPanelButton(panel, keyCode);
	if (btn != NULL) {
		btn->m_desc.bgTexId = texId;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			ImeResource::GetInstance()->GetTexture(texId);
		btn->SetTexture(surf, 2, 0);
	} else if (panel->m_nextPanel != NULL) {
		ImeSetPanelButtonTexId(panel->m_nextPanel, keyCode, texId);
	}
}

uint32_t ImeGetPanelButtonTexId(ImeUnitPanel *panel, int keyCode)
{
	ImeButton *btn = ImeFindPanelButton(panel, keyCode);
	if (btn != NULL)
		return btn->m_desc.bgTexId;
	if (panel->m_nextPanel != NULL)
		return ImeGetPanelButtonTexId(panel->m_nextPanel, keyCode);
	return 0;
}

void ImeUpdatePanelButtonGlow(ImeUnitPanel *panel, int keyCode,
			      const paf::intrusive_ptr<paf::graph::Surface> &surf,
			      ImeButton::GlowCurve curve, float duration)
{
	ImeButton *btn = ImeFindPanelButton(panel, keyCode);
	if (btn != NULL)
		btn->PlayPressGlowAnim(surf, curve, duration);
	else if (panel->m_nextPanel != NULL)
		ImeUpdatePanelButtonGlow(panel->m_nextPanel, keyCode, surf, curve, duration);
}

void ImeForEachPanelButton(ImeUnitPanel *panel, ImePanelButtonVisitorBase *visitor,
			   void *userData)
{
	int32_t count = static_cast<int32_t>(panel->m_rootWidget->m_children.size());
	for (int32_t i = 0; i < count; ++i) {
		paf::ui::Widget *child = panel->m_rootWidget->GetChild(i);
		if (child != NULL && child->IsInherit(ImeButton::TypeName()))
			visitor->Visit(static_cast<ImeButton *>(child), userData);
	}
	if (panel->m_nextPanel != NULL)
		ImeForEachPanelButton(panel->m_nextPanel, visitor, userData);
}

bool ImeHasPanelButtonCode(const ImeUnitPanel *panel, int keyCode)
{
	if (keyCode >= 65586 && keyCode < 65636)
		return true;

	int32_t count = static_cast<int32_t>(panel->m_rootWidget->m_children.size());
	for (int32_t i = 0; i < count; ++i) {
		paf::ui::Widget *child = panel->m_rootWidget->GetChild(i);
		if (child != NULL && child->IsInherit(ImeButton::TypeName())) {
			ImeButton *btn = static_cast<ImeButton *>(child);
			if (static_cast<int>(btn->m_desc.keyCode) == keyCode)
				return true;
		}
	}
	if (panel->m_nextPanel != NULL)
		return ImeHasPanelButtonCode(panel->m_nextPanel, keyCode);
	return false;
}

void ImeShowPanelWithFocus(ImeUnitPanel *panel)
{
	g_bestFocusScore = 0x7FFFFFFE;
	if (panel->m_parentWidget != NULL) {
		panel->m_parentWidget->Show(0xff, NULL, NULL, 0.0f);
		SelectBestFocusButton(panel);
	}
}

void ImeHidePanelWidgets(ImeUnitPanel *panel)
{
	if (panel->m_parentWidget != NULL)
		panel->m_parentWidget->Hide(0.0f, 0.0f);
}

void ImeUnitPanel::ShowPanel()
{
	ImeShowPanelWithFocus(this);
}

void ImeUnitPanel::HidePanel()
{
	ImeHidePanelWidgets(this);
}
