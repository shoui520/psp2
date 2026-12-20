#include "topmenu2_seq.h"

#include <new>
#include <math.h>
#include <string.h>

#include "display_buffers_psp2.h"
#include "firsttouch_seq.h"
#include "menu.h"
#include "sh_heap.h"
#include "snd_sys.h"
#include "touch_sys.h"

#define TOPMENU2_SOURCE_FILE "d:\\sce_prj\\psp2\\wp\\prog\\app\\topmenuseq\\src\\topmenu2_seq.cpp"

extern TouchSys g_touchSys;
extern SndSys g_charaSndSysStorage;
extern CharaInputState g_charaInputStateStorage;
extern CharaSavedataState g_charaSavedataState;
extern CharaTrophyRequestState g_trophyDialogState;
extern unsigned char g_charaDisplayStorage[];
extern unsigned char g_charaCtrlState[];
extern unsigned char g_hintAppState[];
extern int g_topMenuBgmState;

extern "C" {
int sceSndxInstanceDoFade(int handle, float targetVolume, float duration);
int sceSndxInstanceSetVolume(int handle, float volume);
}

extern int g_globeTypeIndex;
extern int g_topMenuVisited;
static float s_alignTwistDeg;
static WpVec4 s_iconBasePositions[CTopMenu2Seq::ICON_NUM];

extern void wpCharaSetupResourceDir(const char *name);
extern void wpCharaReleaseResourceDir(const char *name);
extern void wpCharaSeedRandom();
extern int wpCharaTopMenuBgmStart(void *state);
extern int wpCharaTopMenuBgmStop(void *state, float fade);
extern int wpCharaTopMenuBgmTest(void *state);
extern int wpCharaReloadSoundBank(int *state, const char *name);
extern void wpCharaApplyCameraLighting(WpCamera *camera, GxmCmdBuffer *cmd, int mode);
extern int wpCharaGetStateFlag(const unsigned char *state);
extern int wpCharaOpeningReset(CharaOpeningState *state);
extern CharaOpeningState *wpCharaOpeningCreate();
extern int wpCharaOpeningInit(CharaOpeningState *state, int mode, int heapId, CharaObject *moon);
extern void wpCharaOpeningDestroy(CharaOpeningState *state);
extern int wpCharaOpeningUpdate(CharaOpeningState *state);
extern void wpCharaOpeningRender(CharaOpeningState *state);
extern void wpCharaOpeningRenderOverlay(CharaOpeningState *state);
extern void wpCharaOpeningGetCameraPos(const CharaOpeningState *state, WpVec4 *out);
extern void wpCharaOpeningGetTarget(const CharaOpeningState *state, WpVec4 *out);
extern int wpCharaInputAdvanceTapCounter(CharaInputState *state);
extern int wpCharaInputCheckAllCleared(const CharaInputState *state);
extern int wpCharaPlayNarration(int id, unsigned char loop);
extern int wpCharaStopNarration();
extern void *wpTrophyDialogStateInit(void *state);
extern "C" int wpCharaTrophyRequest(void *state, int trophyId);
struct CharaCtrlSample {
	unsigned int isTriggered(unsigned int mask) const;
};
extern CharaCtrlSample g_charaCtrlSample;
extern int wpRaySphereIntersect(WpVec4 *out, const WpVec4 *center, WpVec4 *dir,
				const WpVec4 *origin, float radius);

extern WpAppSceneBase *wpCreateSlideSeq(int arg);
extern WpAppSceneBase *wpCreateSwSeq(int arg);
extern WpAppSceneBase *wpCreateBbSeq(int arg);
extern WpAppSceneBase *wpGuiCreateApp();
extern WpAppSceneBase *wpCreateGuideSeq();

static inline void wpRecordIgnoredTouch(int *ignored, int touchId)
{
	for (unsigned int i = 0; i < CTopMenu2Seq::IGNORED_TOUCH_NUM; i++) {
		if (ignored[i] != -1 && ignored[i] == touchId)
			return;
	}
	for (unsigned int i = 0; i < CTopMenu2Seq::IGNORED_TOUCH_NUM; i++) {
		if (ignored[i] == -1) {
			ignored[i] = touchId;
			return;
		}
	}
}

static inline void wpProjectScreenRay(WpVec4 *outOrigin, WpVec4 *outDir,
				      short screenX, short screenY,
				      float cameraZ, float nearZ)
{
	WpVec4 eye;
	WpVec4 screen;
	WpVec4 dir;
	wpVec4Set(&eye, 0.0f, 0.0f, cameraZ, 0.0f);
	wpVec4Init(&screen);
	wpVec4Init(&dir);
	screen.x = (static_cast<float>(screenX) - 960.0f) * 0.5f;
	screen.y = (544.0f - static_cast<float>(screenY)) * 0.5f;
	screen.z = cameraZ - nearZ;
	WpVec4 diff;
	wpVec4Sub(&diff, &screen, &eye);
	dir = diff;
	wpVec4Normalize(&dir);
	*outOrigin = screen;
	*outDir = dir;
}

void CTopMenu2Seq::alignIconsTo(const WpVec4 *target)
{
	m_aligning = 1;
	m_alignTarget = *target;

	WpQuat tilt;
	WpQuat twist;
	WpVec4 moved;
	WpVec4 home;
	WpVec4 forward;
	WpVec4 axis;
	WpVec4 dir;
	WpMat4 rot;

	wpQuatInit(&tilt);
	wpQuatInit(&twist);
	wpVec4Init(&moved);
	wpVec4Init(&home);
	wpVec4Set(&forward, 0.0f, 0.0f, 1.0f, 1.0f);
	wpVec4Init(&axis);
	wpVec4Init(&dir);
	wpMat4Identity(&rot);

	dir = *target;
	wpVec4Normalize(&dir);

	WpVec4 cross;
	wpVec4Cross(&cross, &forward, &dir);
	axis = cross;
	wpVec4Normalize(&axis);

	float angle = acosf(wpVec4Dot(&forward, &dir));
	wpQuatAxisAngleVec(&tilt, &axis.x, angle);
	wpQuatAxisAngleVec(&twist, &dir.x, s_alignTwistDeg * 3.1415927f / 180.0f);

	WpQuat combined;
	wpQuatMulB(&combined, &twist, &tilt);
	tilt = combined;
	wpQuatToMat4(&tilt, &rot);

	WpVec4 prev;
	wpVec4Init(&prev);
	for (int i = 0; i < ICON_NUM; i++) {
		CIconBall *ball = &m_icons[i];
		moved = ball->m_homeDir;
		home = ball->m_worldPos;
		wpMat4MulVec(&rot, &moved, &moved);
		prev = moved;
		wpVec4Normalize(&moved);
		wpVec4Normalize(&home);
		WpVec4 spinAxis;
		wpVec4Cross(&spinAxis, &home, &moved);
		ball->m_spinAxis = spinAxis;
		wpVec4Normalize(&ball->m_spinAxis);
		float spinAngle = acosf(wpVec4Dot(&moved, &home));
		ball->setSpinSpeed(spinAngle * 57.29579f * 0.1f);
	}

	s_alignTwistDeg += 0.3f;
	if (m_alignFrames != 0)
		m_alignFrames--;
}

void CTopMenu2Seq::stepIconPhysics()
{
	WpMat4 rot;
	wpMat4Identity(&rot);

	for (unsigned int i = 0; i < ICON_NUM; i++) {
		CIconBall *ball = &m_icons[i];
		WpQuat step;
		WpQuat next;
		wpQuatInit(&step);
		wpQuatAxisAngleVec(&step, &ball->m_spinAxis.x,
				   ball->m_spinSpeed * 3.1415927f / 180.0f);
		wpQuatMulB(&next, &step, &ball->m_rotation);
		ball->m_rotation = next;
		wpVec4Normalize4(reinterpret_cast<WpVec4 *>(&ball->m_rotation));
		wpQuatToMat4(&ball->m_rotation, &rot);
		ball->updatePosition(&rot);

		float slowed = ball->m_spinSpeed - 0.01f;
		if (slowed >= 0.3f)
			ball->setSpinSpeed(slowed);
	}

	if (m_aligning != 0)
		return;

	for (unsigned int i = 0; i < ICON_NUM; i++) {
		CIconBall *a = &m_icons[i];
		for (unsigned int j = i + 1; j < ICON_NUM; j++) {
			CIconBall *b = &m_icons[j];
			WpVec4 delta;
			wpVec4Sub(&delta, &a->m_worldPos, &b->m_worldPos);
			float dist = wpVec4Length(&delta);
			if (dist < m_icons[0].m_size * 2.0f) {
				a->collide(b);
				WpVec4 back;
				WpVec4 normPos;
				wpVec4Set(&back, 0.0f, 0.0f, -1.0f, 0.0f);
				wpVec4Copy(&normPos, &a->m_worldPos);
				wpVec4Normalize(&normPos);
				float facing = wpVec4Dot(&back, &normPos);
				float vol;
				if (facing < 0.0f)
					vol = 1.0f;
				else if (facing < 0.33f)
					vol = 0.5f;
				else if (facing < 0.66f)
					vol = 0.25f;
				else
					vol = 0.15f;
				int handle = g_charaSndSysStorage.playByName("TOP_ICON_SYOTOTU", 1);
				if (handle >= 0)
					sceSndxInstanceSetVolume(handle, vol);
			}
		}
	}
}

int CTopMenu2Seq::updateTouch(bool blocked, short fallbackCoord)
{
	short curX = fallbackCoord;
	short curY = fallbackCoord;
	WpVec4 zero;
	WpVec4 hitPos;
	WpVec4 alignPos;
	wpVec4Set(&zero, 0.0f, 0.0f, 0.0f, 0.0f);
	wpVec4Init(&hitPos);
	wpVec4Init(&alignPos);

	TouchPanel *panel = g_touchSys.getPanel(0);
	TouchSlot *slots = NULL;
	unsigned int slotCount = 0;
	int touchId = -1;
	panel->getCurrentTouches(&slots, &slotCount);

	for (unsigned int i = 0; i < slotCount; i++) {
		int id = slots[i].m_id;
		if (id == -1)
			continue;
		unsigned int k;
		for (k = 0; k < IGNORED_TOUCH_NUM; k++) {
			if (m_ignoredTouchIds[k] != -1 && m_ignoredTouchIds[k] == id)
				break;
		}
		if (k >= IGNORED_TOUCH_NUM) {
			touchId = id;
			curX = static_cast<short>(slots[i].m_x);
			curY = static_cast<short>(slots[i].m_y);
			break;
		}
	}

	for (unsigned int i = 0; i < IGNORED_TOUCH_NUM; i++) {
		if (m_ignoredTouchIds[i] == -1)
			continue;
		bool found = false;
		for (unsigned int j = 0; j < slotCount; j++) {
			if (slots[j].m_id == m_ignoredTouchIds[i]) {
				found = true;
				break;
			}
		}
		if (!found)
			m_ignoredTouchIds[i] = -1;
	}

	if (blocked)
		touchId = -1;
	if (touchId == -1 && g_charaCtrlSample.isTriggered(0xF3F0u) != 0) {
		curX = 2048;
		touchId = 129;
	}

	int hitKind = 1;
	int hitIcon = -1;
	bool globeHit = false;

	if (touchId != -1) {
		WpVec4 tmpHit;
		WpVec4 tmpOrigin;
		wpVec4Init(&tmpOrigin);
		wpVec4Init(&tmpHit);
		float yOff = (544.0f - static_cast<float>(curY)) * 0.5f;

		for (unsigned int i = 0; i < ICON_NUM; i++) {
			CIconBall *ball = &m_icons[i];
			WpVec4 front;
			wpVec4Set(&front, 0.0f, 0.0f, 1.0f, 0.0f);
			if (wpVec4Dot(&ball->m_worldPos, &front) < 0.0f)
				continue;

			WpVec4 rayOrigin;
			WpVec4 rayDir;
			wpProjectScreenRay(&rayOrigin, &rayDir, curX, curY, m_cameraZ, m_nearZ);
			if (wpRaySphereIntersect(&tmpHit, &ball->m_worldPos, &rayDir,
						 &rayOrigin, ball->m_size) == 0)
				continue;

			float dz = tmpHit.z - m_cameraZ;
			float denom = sqrtf(dz * dz);
			short projX = static_cast<short>(
				static_cast<int>(((m_nearZ * tmpHit.x) / denom) * 2.0f + 960.0f + 0.5f));
			short projY = static_cast<short>(
				static_cast<int>(((m_nearZ * tmpHit.y) / denom) * -2.0f + 544.0f + 0.5f));

			WpVec4 snapOrigin;
			WpVec4 snapDir;
			wpProjectScreenRay(&snapOrigin, &snapDir, projX, projY, m_cameraZ, m_nearZ);
			if (wpRaySphereIntersect(&hitPos, &zero, &snapDir,
						 &snapOrigin, ball->m_radius) != 0) {
				hitIcon = static_cast<int>(i);
				hitKind = 2;
				globeHit = false;
				break;
			}
			(void)yOff;
		}

		if (hitIcon == -1 && (curX < 1784 || curX > 1896) && (curY < 954 || curY > 1066)) {
			WpVec4 rayOrigin;
			WpVec4 rayDir;
			wpProjectScreenRay(&rayOrigin, &rayDir, curX, curY, m_cameraZ, m_nearZ);
			if (wpRaySphereIntersect(&hitPos, &zero, &rayDir,
						 &rayOrigin, m_icons[0].m_radius) != 0) {
				globeHit = true;
			} else {
				hitPos.x = 0.0f;
				hitPos.y = 0.0f;
				hitPos.z = 240.0f;
				globeHit = false;
			}
			alignPos = hitPos;
			hitKind = 4;
			hitIcon = ICON_NUM;
		}
	}

	if (m_touchState == 4) {
		if (hitKind == 1) {
			m_globeHit = 0;
			WpVec4 target;
			wpVec4Copy(&target, &m_alignTarget);
			alignIconsTo(&target);
			if (m_alignFrames == 0) {
				m_touchState = 1;
				m_selectedIcon = -1;
				m_activeTouchId = -1;
			}
		} else if (hitKind == 2) {
			CIconBall *ball = &m_icons[hitIcon];
			m_dragStartX = static_cast<uint16_t>(curX);
			m_dragStartY = static_cast<uint16_t>(curY);
			m_dragCurX = static_cast<uint16_t>(curX);
			m_dragCurY = static_cast<uint16_t>(curY);
			ball->m_spinTo = ball->m_spinFrom;
			ball->setSpinSpeed(0.0f);
			ball->m_timer = 0;
			ball->m_held = 1;
			m_touchState = 2;
			if (m_globeHit == 0) {
				wpRecordIgnoredTouch(m_ignoredTouchIds, m_activeTouchId);
				m_activeTouchId = touchId;
				m_selectedIcon = hitIcon;
				g_charaSndSysStorage.playByName("TOP_ICON_TOTCH", 1);
			} else if (m_activeTouchId != touchId) {
				m_activeTouchId = touchId;
				m_selectedIcon = hitIcon;
				g_charaSndSysStorage.playByName("TOP_ICON_TOTCH", 1);
			}
		} else {
			WpVec4 rayOrigin;
			WpVec4 rayDir;
			wpProjectScreenRay(&rayOrigin, &rayDir, curX, curY, m_cameraZ, m_nearZ);
			if (wpRaySphereIntersect(&hitPos, &zero, &rayDir,
						 &rayOrigin, m_icons[0].m_radius) != 0) {
				m_globeHit = 1;
				m_alignFrames = 180;
				WpVec4 target;
				wpVec4Copy(&target, &hitPos);
				alignIconsTo(&target);
			} else if (m_globeHit == 0 || globeHit) {
				WpVec4 defTarget;
				wpVec4Set(&defTarget, 0.0f, 0.0f, 240.0f, 0.0f);
				m_alignFrames = 180;
				WpVec4 target;
				wpVec4Copy(&target, &defTarget);
				alignIconsTo(&target);
				m_globeHit = globeHit ? 1 : 0;
				wpRecordIgnoredTouch(m_ignoredTouchIds, touchId);
			} else {
				m_touchState = 1;
				wpRecordIgnoredTouch(m_ignoredTouchIds, touchId);
				m_selectedIcon = -1;
			}
		}
	} else if (m_touchState == 1) {
		if (hitKind == 2) {
			CIconBall *ball = &m_icons[hitIcon];
			m_dragStartX = static_cast<uint16_t>(curX);
			m_dragStartY = static_cast<uint16_t>(curY);
			m_dragCurX = static_cast<uint16_t>(curX);
			m_dragCurY = static_cast<uint16_t>(curY);
			ball->m_spinTo = ball->m_spinFrom;
			ball->setSpinSpeed(0.0f);
			ball->m_timer = 0;
			m_icons[m_selectedIcon].m_held = 1;
			m_touchState = 2;
			m_activeTouchId = touchId;
			m_selectedIcon = hitIcon;
			g_charaSndSysStorage.playByName("TOP_ICON_TOTCH", 1);
		} else if (hitKind == 4) {
			WpVec4 targetNorm;
			wpVec4Copy(&targetNorm, &alignPos);
			wpVec4Normalize(&targetNorm);
			int alignedCount = 0;
			for (unsigned int i = 0; i < ICON_NUM; i++) {
				WpVec4 iconNorm;
				wpVec4Copy(&iconNorm, &m_icons[i].m_worldPos);
				wpVec4Normalize(&iconNorm);
				if (wpVec4Dot(&targetNorm, &iconNorm) < 0.7071f)
					break;
				alignedCount++;
			}
			if (alignedCount == ICON_NUM)
				g_charaSndSysStorage.playByName("TOP_ICON_SEIRETSU_S", 1);
			else
				g_charaSndSysStorage.playByName("TOP_ICON_SEIRETSU", 1);
			m_alignFrames = 180;
			WpVec4 target;
			wpVec4Copy(&target, &alignPos);
			alignIconsTo(&target);
			m_touchState = 4;
			m_activeTouchId = touchId;
			m_selectedIcon = hitIcon;
			m_globeHit = globeHit ? 1 : 0;
		}
	} else if (m_touchState == 2) {
		if (hitKind == 1) {
			m_icons[m_selectedIcon].m_held = 0;
			float dx = static_cast<float>(m_dragCurX - m_dragStartX);
			float dy = static_cast<float>(m_dragCurY - m_dragStartY);
			float dist = sqrtf(dy * dy + dx * dx);
			if (dist < 12.0f) {
				g_charaSndSysStorage.playByName("TOP_PICT_TOUCH", 1);
				WpAppMenu *menu = reinterpret_cast<WpAppMenu *>(g_hintAppState);
				switch (m_selectedIcon) {
				case 0:
					menu->startApp("top_1st_help");
					wpCharaPlayNarration(9, 0);
					break;
				case 1:
					menu->startApp("top_slide_help");
					wpCharaPlayNarration(10, 0);
					break;
				case 2:
					menu->startApp("top_bb_help");
					wpCharaPlayNarration(11, 0);
					break;
				case 3:
					menu->startApp("top_sw_help");
					wpCharaPlayNarration(12, 0);
					break;
				case 4:
					menu->startApp("top_hf_help");
					wpCharaPlayNarration(13, 0);
					break;
				default:
					break;
				}
			} else {
				g_charaSndSysStorage.playByName("TOP_ICON_HAJIKU", 1);
			}
			m_touchState = 1;
			m_selectedIcon = -1;
		} else if (m_activeTouchId == touchId) {
			WpVec4 rayOrigin;
			WpVec4 rayDir;
			wpProjectScreenRay(&rayOrigin, &rayDir, curX, curY, m_cameraZ, m_nearZ);
			if (wpRaySphereIntersect(&hitPos, &zero, &rayDir,
						 &rayOrigin, m_icons[0].m_radius) == 0) {
				m_icons[m_selectedIcon].m_held = 0;
				m_touchState = 1;
				m_selectedIcon = -1;
				wpRecordIgnoredTouch(m_ignoredTouchIds, touchId);
				g_charaSndSysStorage.playByName("TOP_ICON_HAJIKU", 1);
			} else {
				CIconBall *ball = &m_icons[m_selectedIcon];
				ball->m_spinTo = hitPos;
				ball->calcSpin();
				ball->m_spinFrom = hitPos;
				m_dragCurX = static_cast<uint16_t>(curX);
				m_dragCurY = static_cast<uint16_t>(curY);
			}
		} else {
			m_touchState = 1;
			wpRecordIgnoredTouch(m_ignoredTouchIds, touchId);
			m_selectedIcon = -1;
		}
	}

	stepIconPhysics();
	return 0;
}

WpAppSceneBase *CTopMenu2Seq::pollMenu(int *outAnyEvent, int *outExitEvent)
{
	*outAnyEvent = 0;
	*outExitEvent = 0;
	if (m_openingActive != 0)
		return NULL;

	WpAppMenu *menu = reinterpret_cast<WpAppMenu *>(g_hintAppState);
	WpMenuUpdateResult result;
	menu->update(&result);

	if (m_bgmVolumeState != result.m_appState) {
		float vol = (result.m_appState == 0 || result.m_appState == 1) ? 0.25f : 1.0f;
		wpCharaTopMenuBgmSetVolume(&g_topMenuBgmState, vol);
	}
	m_bgmVolumeState = result.m_appState;

	if (result.m_action != -1) {
		*outAnyEvent = 1;
		if (result.m_action == 1) {
			wpCharaInputStateSet1(&g_charaInputStateStorage, 1);
		} else if (result.m_action == 12 && m_pict.isIconLoop()) {
			g_charaSndSysStorage.playByName("TOP_MOV_TOUCH", 1);
			menu->startApp("guide_help");
		}
		if (result.m_appState == 0) {
			if (result.m_action == 14) {
				*outExitEvent = 1;
			} else if (result.m_action == 8) {
				wpCharaStopNarration();
			} else if (result.m_action == 0) {
				m_launching = 1;
				if (strcmp(result.m_appName, "top_1st_help") == 0) {
					wpCharaInputStateMarkTag(&g_charaInputStateStorage, 0);
					void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CFirstTouchSeq), false);
					if (mem != NULL)
						return new (mem) CFirstTouchSeq();
					return NULL;
				}
				if (strcmp(result.m_appName, "top_slide_help") == 0) {
					return wpCreateSlideSeq(
						reinterpret_cast<int>(wpCharaInputStateMarkTag(&g_charaInputStateStorage, 1)));
				}
				if (strcmp(result.m_appName, "top_sw_help") == 0) {
					return wpCreateSwSeq(
						reinterpret_cast<int>(wpCharaInputStateMarkTag(&g_charaInputStateStorage, 3)));
				}
				if (strcmp(result.m_appName, "top_bb_help") == 0) {
					return wpCreateBbSeq(
						reinterpret_cast<int>(wpCharaInputStateMarkTag(&g_charaInputStateStorage, 2)));
				}
				if (strcmp(result.m_appName, "top_hf_help") == 0) {
					wpCharaInputStateMarkTag(&g_charaInputStateStorage, 4);
					return wpGuiCreateApp();
				}
				if (strcmp(result.m_appName, "guide_help") == 0) {
					return wpCreateGuideSeq();
				}
			}
		}
	}
	return NULL;
}

void CTopMenu2Seq::onEnter()
{
	wpCharaSetupResourceDir("topmenu2");

	unsigned int width = 0;
	unsigned int height = 0;
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	display->getBuffers(&width, &height);

	m_camera.setup(16.0f, 9.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f);

	char resPath[20];
	char locPath[24];
	memcpy(resPath, "graphics/topmenu2/", 19);
	memcpy(locPath, "graphics/topmenu2/xx", 21);
	strcpy(locPath + strlen(locPath) - 2, wpCharaInputStateGetDir(&g_charaInputStateStorage));
	strcat(locPath, "/");
	wpCharaSetBasePathStorages(resPath, locPath);

	wpCharaSeedRandom();
	m_globe.init(&m_camera, 200.0f);

	WpCharaLoadOptions options[4];
	for (int i = 0; i < 4; i++) {
		options[i].m_attrSet = 0;
		options[i].m_attrMask = 0xFFFFFFFFu;
		options[i].m_blendSet = 0;
		options[i].m_blendMask = 0xFFFFFFFFu;
		options[i].m_stateSet = 0;
		options[i].m_stateMask = 0;
		options[i].m_useOverride = 0;
		options[i].m_priority = 2;
		options[i].m_userArgA = 0;
		options[i].m_userArgB = 0;
	}
	options[0].m_attrSet = 0;
	options[0].m_attrMask = 0x80000003u;
	options[0].m_blendSet = 0;
	options[0].m_blendMask = 0x80000003u;
	options[1].m_attrSet = 0;
	options[1].m_attrMask = 0x80000012u;
	options[1].m_blendSet = 0;
	options[1].m_blendMask = 0x80000014u;
	options[2].m_attrSet = 0;
	options[2].m_attrMask = 0x80000011u;
	options[2].m_blendSet = 0;
	options[2].m_blendMask = 0x80000013u;
	options[3].m_attrSet = 0;
	options[3].m_attrMask = 0x80000013u;
	options[3].m_blendSet = 0;
	options[3].m_blendMask = 0x80000015u;

	m_globe.m_globeModel.allocateHeapHandle(
		"customshader_moon.irm", reinterpret_cast<unsigned int *>(options), 4);
	m_globe.m_globeModel.m_position.x = 0.0f;
	m_globe.m_globeModel.m_position.y = 0.0f;
	m_globe.m_globeModel.m_position.z = 0.0f;

	m_globe.initType(g_globeTypeIndex);

	options[0].m_attrMask = 0xFFFFFFDFu;
	options[0].m_blendSet = 0;
	options[0].m_blendMask = 0xFFFFFBFFu;
	options[0].m_stateSet = 0;
	m_bgModel.initMenuObject(&m_camera);
	m_bgModel.allocateHeapHandle("top_menu_bg.irm", reinterpret_cast<unsigned int *>(options), 1);

	m_bgCamera.setup(16.0f, 9.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f);
	m_pict.init(&m_bgCamera);

	float orbitRadius = m_globe.m_size + 40.0f;
	float baseCoords[ICON_NUM][3];
	memcpy(baseCoords, s_iconBasePositions, sizeof(baseCoords));
	baseCoords[0][2] = orbitRadius;
	baseCoords[1][0] = orbitRadius;
	baseCoords[2][0] = -orbitRadius;
	baseCoords[3][1] = orbitRadius;
	baseCoords[4][1] = -orbitRadius;

	for (unsigned int i = 0; i < ICON_NUM; i++) {
		WpVec4 basePos;
		wpVec4Set(&basePos, baseCoords[i][0], baseCoords[i][1], baseCoords[i][2], 1.0f);
		m_icons[i].init(&m_camera, 40.0f, orbitRadius, &basePos);
		m_icons[i].load(g_globeTypeIndex, static_cast<int>(i),
				reinterpret_cast<unsigned int *>(options), 1);
		m_icons[i].setScale(4.0f, 4.0f, 4.0f);
	}

	WpVec4 startOrigin;
	WpVec4 startHit;
	WpVec4 center;
	WpVec4 startDir;
	wpVec4Set(&startOrigin, 100.0f, 0.0f, m_icons[0].m_radius, 1.0f);
	wpVec4Init(&startHit);
	wpVec4Set(&center, 0.0f, 0.0f, 0.0f, 1.0f);
	wpVec4Set(&startDir, 0.0f, 0.0f, -1.0f, 1.0f);
	WpVec4 startDirCopy;
	wpVec4Copy(&startDirCopy, &startDir);
	if (wpRaySphereIntersect(&startHit, &center, &startDirCopy, &startOrigin, m_icons[0].m_radius) == 0)
		wpHeapAssert("is_intersect", TOPMENU2_SOURCE_FILE, 1107);

	WpMat4 rot;
	wpMat4Identity(&rot);
	for (unsigned int i = 0; i < ICON_NUM; i++) {
		wpMat4IdentityColumns(&rot);
		wpMat4RotateZ(&rot, static_cast<float>(i) * 72.0f * 3.1415927f / 180.0f);
		wpMat4MulVec(&rot, &m_icons[i].m_homeDir, &startHit);
	}

	const int tagOrder[ICON_NUM] = { 0, 1, 2, 3, 4 };
	int unplayed = -1;
	for (unsigned int i = 0; i < ICON_NUM; i++) {
		if (wpCharaInputStateGetTag(&g_charaInputStateStorage, tagOrder[i]) == 0) {
			unplayed = static_cast<int>(i);
			break;
		}
	}
	m_unplayedIcon = unplayed;
	if (unplayed >= 0) {
		m_savedIconPos = m_icons[unplayed].m_homeDir;
		wpVec4Set(&m_icons[unplayed].m_homeDir, 0.0f, 0.0f, 240.0f, 1.0f);
	}

	m_camera.setFov(37.0f, 0.1f, 1000.0f);
	m_cameraZ = 700.0f;
	m_camera.lookAt(0.0f, 0.0f, 700.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	m_bgCamera.setOrthographic(1.0f, 0.1f, 1000.0f);
	m_bgCamera.lookAt(0.0f, 0.0f, m_cameraZ, 0.0f, 0.0f, 0.0f, 0.0f);

	float bgDist = m_icons[0].m_radius + m_icons[0].m_size;
	float bgScale = (bgDist + m_cameraZ) / m_camera.getFovScale();
	m_touchState = 1;
	m_alignFrames = 0;
	m_selectedIcon = -1;
	m_activeTouchId = -1;
	m_bgModel.m_scaleX = bgScale;
	m_bgModel.m_scaleY = bgScale;
	m_bgModel.m_scaleZ = 1.0f;
	m_nearZ = m_camera.getFovScale();
	m_bgModel.m_position.x = 0.0f;
	m_bgModel.m_position.y = 0.0f;
	m_bgModel.m_position.z = -bgDist;
	for (unsigned int i = 0; i < IGNORED_TOUCH_NUM; i++)
		m_ignoredTouchIds[i] = -1;

	g_touchSys.setPanelEnabled(0, true);
	g_touchSys.setPanelEnabled(1, true);
	g_charaSndSysStorage.loadResource("/sound/WP_TOP_SE.sxd", 1);
	m_turnSeHandle = g_charaSndSysStorage.playByName("TOP_TURN_GLOBE", 1);
	if (wpCharaTopMenuBgmTest(&g_topMenuBgmState) != 0)
		wpCharaTopMenuBgmStop(&g_topMenuBgmState, 0.0f);
	wpCharaReloadSoundBank(&g_topMenuBgmState, "BGM_TopMenu.sxd");
	wpCharaTopMenuBgmStart(&g_topMenuBgmState);

	WpAppMenu *menu = reinterpret_cast<WpAppMenu *>(g_hintAppState);
	menu->loadGroup(0);
	menu->startApp("top_app");
	m_bgmVolumeState = 4;

	g_touchSys.setPanelEnabled(0, false);
	g_touchSys.setPanelEnabled(1, false);

	WpVec4 preTarget;
	wpVec4Set(&preTarget, 0.0f, 0.0f, orbitRadius, 1.0f);
	for (unsigned int frame = 0; frame < 60; frame++) {
		stepIconPhysics();
		for (int i = 0; i < ICON_NUM; i++)
			m_icons[i].m_model.update(0.0f);
		WpVec4 target;
		wpVec4Copy(&target, &preTarget);
		alignIconsTo(&target);
	}
	m_alignFrames = 0;
	g_touchSys.setPanelEnabled(0, true);
	g_touchSys.setPanelEnabled(1, true);

	if (m_unplayedIcon != -1)
		m_icons[m_unplayedIcon].setSpinSpeed(0.0f);

	const int narrationMap[ICON_NUM] = { 4, 5, 6, 7, 8 };
	if (g_charaInputStateStorage.m_stateBytes[0] != 0) {
		for (unsigned int i = 0; i < ICON_NUM; i++) {
			if (wpCharaInputStateGetTag(&g_charaInputStateStorage, tagOrder[i]) == 0) {
				wpCharaPlayNarration(narrationMap[i], 1);
				m_icons[i].setBlink(1);
				break;
			}
		}
	} else {
		m_icons[m_unplayedIcon].setBlink(1);
	}

	if (g_topMenuVisited != 0) {
		if (m_unplayedIcon == -1)
			wpCharaPlayNarration(30, 0);
		else
			m_icons[m_unplayedIcon].m_homeDir = m_savedIconPos;
		m_openingActive = 0;
		m_opening = NULL;
	} else {
		m_opening = wpCharaOpeningCreate();
		int mode = (g_charaInputStateStorage.m_stateBytes[0] != 0) ? 1 : 0;
		wpCharaOpeningInit(m_opening, mode, m_bgModel.getHeapId(), &m_globe.m_globeModel);
		m_openingActive = 1;
	}

	m_openingDone = 0;
	m_launching = 0;
	m_ambientPending = 1;
	m_prevGlobeState = m_globe.m_state;

	wpCharaInputAdvanceTapCounter(&g_charaInputStateStorage);
	if (wpCharaInputCheckAllCleared(&g_charaInputStateStorage) != 0)
		wpCharaTrophyRequest(wpTrophyDialogStateInit(&g_trophyDialogState), 1);

	TouchPanel *panel = g_touchSys.getPanel(0);
	TouchSlot *slots = NULL;
	unsigned int count = 0;
	if (panel->getCurrentTouches(&slots, &count) != 0) {
		for (unsigned int i = 0; i < IGNORED_TOUCH_NUM; i++)
			m_ignoredTouchIds[i] = slots[i].m_id;
	}
}

void CTopMenu2Seq::onPause()
{
	g_globeTypeIndex++;
	if (g_globeTypeIndex == m_globe.getTypeNum())
		g_globeTypeIndex = 0;

	m_bgModel.cleanup();
	for (int i = 0; i < ICON_NUM; i++)
		m_icons[i].cleanup();
	m_pict.cleanup();
	m_globe.cleanup();

	g_touchSys.setPanelEnabled(1, false);
	g_charaSndSysStorage.releaseResource(1);
	wpCharaTopMenuBgmStop(&g_topMenuBgmState, 3.0f);

	if (m_opening != NULL)
		wpCharaOpeningDestroy(m_opening);
	if (g_topMenuVisited == 0)
		g_topMenuVisited = 1;

	wpCharaReleaseResourceDir("topmenu2");
	wpCharaSavedataSave(&g_charaSavedataState, 0);
}

WpAppSceneBase *CTopMenu2Seq::update()
{
	m_aligning = 0;
	g_touchSys.update();

	int anyEvent = 0;
	int exitEvent = 0;
	WpAppSceneBase *next = pollMenu(&anyEvent, &exitEvent);
	if (exitEvent != 0) {
		sceSndxInstanceDoFade(m_turnSeHandle, 0.0f, 2.0f);
		sceSndxInstanceDoFade(m_ambSeHandle, 0.0f, 2.0f);
		wpCharaTopMenuBgmFadeOut(&g_topMenuBgmState, 0.0f, 2.0f);
	}
	if (next != NULL)
		return next;

	if (m_openingDone != 0) {
		m_openingDone = 0;
		m_openingActive = 0;
	}

	if (m_openingActive != 0) {
		int finished = wpCharaOpeningUpdate(m_opening);
		WpVec4 camPos;
		wpVec4Init(&camPos);
		wpCharaOpeningGetCameraPos(m_opening, &camPos);
		m_camera.setFov(37.0f, 0.1f, 1000.0f);
		m_camera.lookAt(camPos.x, camPos.y, m_cameraZ, camPos.x, camPos.y, 0.0f, 0.0f);

		WpVec4 target;
		wpVec4Init(&target);
		wpCharaOpeningGetTarget(m_opening, &target);
		WpVec4 targetCopy;
		wpVec4Copy(&targetCopy, &target);
		alignIconsTo(&targetCopy);
		stepIconPhysics();
		m_globe.updateIdle();

		if (finished != 0) {
			if (m_unplayedIcon >= 0)
				m_icons[m_unplayedIcon].m_homeDir = m_savedIconPos;
			m_openingDone = 1;
			if (g_charaInputStateStorage.m_stateBytes[0] == 0) {
				g_charaInputStateStorage.m_stateBytes[0] = 1;
				wpCharaSavedataSave(&g_charaSavedataState, 0);
			}
		}
	} else {
		if (m_ambientPending != 0) {
			m_ambientPending = 0;
			switch (g_globeTypeIndex) {
			case 0:
				m_ambSeHandle = g_charaSndSysStorage.playByName("TOP_TURN_AMB_TRAFFIC", 1);
				break;
			case 1:
				m_ambSeHandle = g_charaSndSysStorage.playByName("TOP_TURN_AMB_RAIN", 1);
				break;
			case 2:
				m_ambSeHandle = g_charaSndSysStorage.playByName("TOP_TURN_AMB_WOOD", 1);
				break;
			case 3:
				m_ambSeHandle = g_charaSndSysStorage.playByName("TOP_TURN_AMB_NIGHT", 1);
				break;
			default:
				break;
			}
		}

		if (m_prevGlobeState != m_globe.m_state) {
			m_prevGlobeState = m_globe.m_state;
			float vol = (m_globe.m_state == 1) ? 0.0f : 1.0f;
			sceSndxInstanceDoFade(m_turnSeHandle, vol, 0.5f);
			sceSndxInstanceDoFade(m_ambSeHandle, vol, 0.5f);
		}

		m_camera.setFov(37.0f, 0.1f, 1000.0f);
		m_camera.lookAt(0.0f, 0.0f, m_cameraZ, 0.0f, 0.0f, 0.0f, 0.0f);
		m_bgCamera.setOrthographic(1.3f, 0.1f, 1000.0f);
		m_bgCamera.lookAt(0.0f, 0.0f, m_cameraZ, 0.0f, 0.0f, 0.0f, 0.0f);

		updateTouch(anyEvent != 0, 0);
		m_globe.updateTouch();
		m_pict.update();
	}

	m_bgModel.update(0.0f);
	m_globe.m_globeModel.update(0.0f);
	for (int i = 0; i < ICON_NUM; i++)
		m_icons[i].update();

	return NULL;
}

int CTopMenu2Seq::render()
{
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2c);
	unsigned char *manager = reinterpret_cast<unsigned char *>(&g_charaHeapManager);

	WpVec4 iconLights[ICON_NUM];
	for (int i = 0; i < ICON_NUM; i++)
		wpVec4Init(&iconLights[i]);
	for (int i = 0; i < ICON_NUM; i++)
		iconLights[i] = m_icons[i].m_worldPos;

	m_globe.render(iconLights, ICON_NUM);

	unsigned char passFlag = 0;
	if (m_openingActive != 0)
		wpCharaOpeningRender(m_opening);
	else {
		passFlag = 1;
		m_pict.renderSurface();
	}

	display->beginScene(NULL, NULL, passFlag);
	cmd->emit(20, 0);
	cmd->emit(26, 0);
	cmd->emit(16, 0x00400000u);
	cmd->emit(39, 2);
	wpCharaApplyCameraLighting(&m_camera, cmd, 1);

	if (m_openingActive != 0) {
		if (wpCharaGetStateFlag(reinterpret_cast<const unsigned char *>(m_opening)) == 1) {
			for (int i = 0; i < ICON_NUM; i++)
				m_icons[i].render(cmd, 0);
		}
		wpCharaManagerBeginScene(manager, cmd, &m_camera);
		cmd->emit(16, 0x00C00000u);
		wpCharaManagerFlushQueue(manager, cmd, 0);
		cmd->emit(16, 0x00400000u);
		wpCharaManagerSubmitData(manager);
		display->endScene(0);
		wpCharaOpeningRenderOverlay(m_opening);
		return 0;
	}

	wpCharaManagerBeginScene(manager, cmd, &m_camera);
	m_bgModel.render(0);
	m_globe.m_globeModel.render(0);
	for (int i = 0; i < ICON_NUM; i++)
		m_icons[i].render(cmd, 0);

	cmd->emit(16, 0x00C00000u);
	wpCharaManagerFlushQueue(manager, cmd, 1);
	cmd->emit(16, 0x00400000u);
	wpCharaManagerSubmitData(manager);

	m_pict.render();
	for (int i = 0; i < ICON_NUM; i++)
		m_icons[i].renderTrail(cmd);

	reinterpret_cast<WpAppMenu *>(g_hintAppState)->render(cmd);
	display->endScene(1);
	return 0;
}

int CTopMenu2Seq::isFinished()
{
	if (m_openingActive != 0)
		wpCharaOpeningReset(m_opening);
	return 0;
}
