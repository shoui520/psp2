#pragma once

#include <stddef.h>
#include <stdint.h>
#include <map>
#include <string>
#include <vector>

#include "clear_obj.h"
#include "render_light_system.h"
#include "sh_log.h"
#include "wp_math.h"

struct WpModelInstance;
struct WpModelPose;
struct CharaManagerStorage;
struct WpShaderContext;
struct WpModelTexture;
struct WpModelTextureManager;
struct WpCharaAlphaParam;
struct WpCharaUvOffsetParam;
class WpCamera;

unsigned int *wpCharaInitObjectStateBlock(unsigned int *block);
int wpCharaResetMotCtrl(void *object);
int wpCharaResetMotCtrlAlt(void *object);

struct CharaAnimPlayer {
	__attribute__((always_inline)) CharaAnimPlayer()
		: m_channel(0)
		, m_source(0)
		, m_time(0.0f)
		, m_prevTime(0.0f)
		, m_step(1.0f / 60.0f)
		, m_repeatCount(0)
		, m_finished(0)
	{
	}

	void *m_channel;
	void *m_source;
	float m_time;
	float m_prevTime;
	float m_step;
	int m_repeatCount;
	uint8_t m_finished;
};

struct CharaMotDataHeader {
	unsigned int m_magic;
	uint8_t m_mid[12];
	unsigned short m_blockCount;
	unsigned short m_fieldCount;
	uint8_t m_reservedHeader[12];
	unsigned int m_tableOffset;
	uint8_t m_reservedTable[8];
	unsigned int m_fieldOffset;
	uint8_t m_fieldTail[12];
	unsigned int m_blendRecordCount;
};

struct CharaMotStateBlock {
	void *m_buffer;
	unsigned int m_bufferSize;
	void *m_bufferBase;
	unsigned int m_capacity;
	unsigned int m_reserved;
	unsigned int m_arenaSize;
	unsigned int m_blockBytes;
	unsigned int m_nodeBytes;
	unsigned int m_alignedBlocks;
	unsigned int m_alignedNodes;
	unsigned int m_combinedBytes;
	unsigned int m_headerSize;
	unsigned int m_extra;
	const CharaMotDataHeader *m_header;
};

struct CharaMotionController {
	CharaMotionController()
	{
		wpCharaResetMotCtrl(this);
	}

	CharaMotStateBlock m_state;
	void *m_buffer;
	unsigned int m_bufferSize;
	void *m_motionData;
	char m_names[32][16];
	void *m_dataPtrs[32];
	void *m_channel;
	unsigned int m_nameCount;
	uint8_t m_nameTail[4];
	float m_matrix[12];
	void *m_blendBuffer;
	float m_time;
	float m_fallbackDt;
	int m_repeatCount;
	float m_prevTime;
	float m_limit;
	uint8_t m_active;
	uint8_t m_reverse;
	uint8_t m_modeState[2];
	float m_rate;
};

/* allocateHeapHandle load parameters. */
struct WpCharaLoadOptions {
	unsigned int m_attrSet;
	unsigned int m_attrMask;
	unsigned int m_blendSet;
	unsigned int m_blendMask;
	unsigned int m_stateSet;
	unsigned int m_stateMask;
	uint8_t m_useOverride;
	uint8_t m_overridePad[3];
	int m_priority;
	int m_userArgA;
	int m_userArgB;
};

/* Mersenne Twister state used by the sndx random helpers. */
struct WpSndxMtState {
	unsigned int m_index;
	unsigned int m_state[624];
};

int wpSndxMtSeed(WpSndxMtState *state, unsigned int seed);
unsigned int wpSndxMtGenerate(WpSndxMtState *state);

struct CharaSubObject : public CharaMotionController {
	CharaSubObject()
	{
		wpCharaResetMotCtrlAlt(this);
	}

	CharaAnimPlayer m_players[24];
};

/* Core character-object state. Layout follows the object initialization and
 * update paths in chara_object. Embedded objects start on 8-byte boundaries
 * (CTopObj::m_model at +0x20, CPict at +8), while derived members reuse the
 * tail padding after m_pTransparency (CGlobeModel::m_type at +0xB44). */
class __attribute__((aligned(8))) CharaObject {
public:
	CharaObject()
		: m_heapId(0)
		, m_pUvOffset(0)
		, m_pTransparency(0)
	{
		wpVec4Init(&m_position);
		wpVec4Init(reinterpret_cast<WpVec4 *>(m_quaternion));
		wpMat4Identity(reinterpret_cast<WpMat4 *>(m_localMatrix));
		wpVec4Init(reinterpret_cast<WpVec4 *>(&m_scaleX));
		wpCharaInitObjectStateBlock(reinterpret_cast<unsigned int *>(&m_geometry));
		WpVec4 *ctrlVecs = reinterpret_cast<WpVec4 *>(m_controllerState + 16);
		for (int i = 0; i < 2; i++) {
			wpVec4Init(&ctrlVecs[i * 3 + 0]);
			wpVec4Init(&ctrlVecs[i * 3 + 1]);
			wpVec4Init(&ctrlVecs[i * 3 + 2]);
		}
	}

	int allocateHeapHandle(const char *name, unsigned int *params, int mode);
	int setHeapHandle(int id);
	int getHeapId();
	int isModeCurrent();
	virtual ~CharaObject() {}
	virtual int initMenuObject(WpCamera *camera);
	virtual void cleanup();
	virtual void update(float dt);
	virtual void render(int variant);
	virtual CharaObject *setPendingModeReset();
	virtual CharaObject *setPendingModeTwo();
	void renderDirect(int arg);
	void renderWithMatrices(const void *matrices, int variant);
	void setUvOffset(float offsetU, float speedU, float offsetV, float speedV);
	void ensureAlphaParam();
	void queueWithLight(void *lightDesc, int arg);

	int m_currentMode;
	int m_pendingMode;
	uint8_t m_modeLocked;
	uint8_t m_modeState[3];
	float m_modeParam;
	WpVec4 m_position;
	float m_eulerX;
	float m_eulerY;
	float m_eulerZ;
	uint8_t m_eulerState[8];
	float m_quaternion[4];
	float m_localMatrix[16];
	uint8_t m_useLocalMatrix;
	uint8_t m_useQuaternion;
	uint8_t m_scaleState[2];
	float m_scaleX;
	float m_scaleY;
	float m_scaleZ;
	uint8_t m_scaleTail[4];
	float m_modeTimer;
	WpCamera *m_camera;
	WpVertexBuffer m_geometry;
	int m_heapId;
	void *m_heapPtr;
	void *m_globalPtr;
	WpLightDesc m_lightDesc;
	uint8_t m_controllerState[112];
	unsigned int m_preSubStateWord;
	uint8_t m_preSubState[4];
	CharaMotionController m_motion;
	CharaSubObject m_layers;
	float m_worldMatrix[16];
	uint8_t m_initialized;
	uint8_t m_initializedState[3];
	WpCharaUvOffsetParam *m_pUvOffset;
	WpCharaAlphaParam *m_pTransparency;

	WpCharaAlphaParam *getTransparency()
	{
		if (m_pTransparency == NULL)
			wpHeapLog("m_pTransparency",
				  "D:/sce_prj/psp2/wp/prog/wp//../app/chara/inc/chara.h", 188, "aaa");
		return m_pTransparency;
	}
};

struct CharaHeapEntry {
	unsigned int m_referenceCount;
	void *m_resource;
	WpModelInstance *m_model;
};

struct CharaInputTimers {
	unsigned long long m_minTimeA;
	unsigned long long m_minTimeB;
	unsigned long long m_minTimeC;
	unsigned long long m_minTimeD;
	unsigned long long m_maxTimeI;
	unsigned long long m_minTimeE;
	unsigned long long m_minTimeF;
	unsigned long long m_minTimeG;
	unsigned long long m_minTimeH;
};

struct CharaInputState {
	uint8_t m_stateBytes[37];
	uint8_t m_tags[7];
	unsigned int m_stateWord;
	uint8_t m_enabledFlag;
	uint8_t m_initializedFlag;
	uint8_t m_transitionPad[2];
	unsigned int m_transitionWord;
	CharaInputTimers m_timers;
	unsigned int m_slotCounters[9];
	unsigned int m_counter;
	unsigned long long m_cycleCounter;
	uint8_t m_flags[5];
	uint8_t m_flagsPad[7];
	unsigned int m_direction;
	uint8_t m_directionState[8];
	unsigned int m_target;
};

struct CharaSavedataState {
	int m_threadId;
	int m_phase;
	int m_queueTokenA;
	int m_queueTokenB;
	int m_result;
	int m_resultFlags;
};

struct CharaTrophyRequestState {
	int m_state;
	int m_threadId;
	std::vector<int> m_queue;
};

struct WpResourceLookup {
	std::string m_name;
	std::string m_basePath;
	void *m_file;
	std::map<std::string, unsigned int> m_records;

	WpResourceLookup(const std::string &name, const std::string &basePath, void *file);
};

/* Touch-drag trackball: m_rotation accumulates the drag from (m_startX,
 * m_startY); m_axis/m_angle hold the last step for inertia. */
struct WpCharaVecPair {
	WpQuat m_base;
	WpQuat m_rotation;
	int m_startX;
	int m_startY;
	uint8_t m_flags[2];
	int m_mode;
	WpVec4 m_axis;
	float m_angle;
};

WpCharaVecPair *wpCharaVecPairInit(WpCharaVecPair *pair);
void wpCharaVecPairDrag(WpCharaVecPair *pair, int x, int y);

struct CharaSubTrack {
	unsigned int m_streamFields[12];
};

struct CharaSubTrackBounds {
	unsigned int m_baseOffset;
	unsigned int m_endOffset;
	unsigned int m_midOffset;
	unsigned int m_endExtraA;
	unsigned int *m_mask;
	unsigned int m_endExtraB;
};

struct CharaObjectStateBlock {
	uint8_t m_initialized;
	uint8_t m_stateBytes[7];
	unsigned int m_operationState[4];
	uint8_t m_finished;
	uint8_t m_tail[3];
};

struct CharaAppObjectSubState {
	unsigned int m_owner;
	unsigned int m_state[3];
	unsigned char m_flags[2];
	unsigned char m_tail[2];
};

struct CharaTextureSlot {
	const WpModelTexture *m_texture;
	uint8_t m_bound;
	uint8_t m_tail[3];
};

struct CharaAppObjectEntries {
	unsigned int m_value;
	void *m_owner;
	void **m_entries;
	void **m_entriesEnd;
	void **m_capacity;
	unsigned int m_count;
};

struct CharaShaderPatcherState {
	unsigned int m_status;
	unsigned int m_reserved;
	unsigned long long m_data[4];
};

struct CharaShaderPatcherOutput {
	unsigned long long m_data[4];
};

struct WpCharaManagerSpan {
	unsigned int *m_storage;
	unsigned int *m_entries[3];
	unsigned int m_counts[3];
	unsigned int m_locks[3];
};

struct CharaManagerStorage {
	CharaHeapEntry m_entries[512];
	WpShaderContext *m_shaderContext;
	WpCharaManagerSpan m_shaderSpan;
	WpModelTextureManager *m_textureManager;
};

extern CharaManagerStorage g_charaHeapManager;
extern CharaInputState g_charaInputStateStorage;
extern CharaSavedataState g_charaSavedataState;
extern unsigned int g_charaSubObjectRegistry[8];
extern const char *const g_charaInputDirTable[18];
extern WpModelTextureManager *g_charaTextureManager;
extern unsigned char g_shaderPatcherObject[84];
extern unsigned char g_charaDisplayStorage[];

int wpCharaFlushRange(unsigned int address, unsigned int count);
void *wpCharaHeapAllocPtr(void *manager, int id);
int wpCharaHeapReleaseWithId(void *manager, int id, void *ptr);
int wpCharaHeapReleaseId(void *manager, int id);
void wpCharaSubObjectDestroy(CharaMotionController *ctrl);
int wpCharaStreamElementTeardown(unsigned int *element);
int wpCharaManagerSubmitData(unsigned char *manager);
void wpCharaManagerBeginScene(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);
void wpCharaManagerFlushQueue(unsigned char *manager, GxmCmdBuffer *cmd, unsigned char flag);
unsigned int *wpCharaManagerFinalizeSubmit(unsigned char *submitData);
unsigned int wpCharaInputStateGetMode(void *state);
void wpCharaInputStateSet1(void *state, int value);
unsigned int wpCharaInputStateGetEnabled(void *state);
int wpCharaInputStateGetTag(void *state, int index);
void *wpCharaInputStateMarkTag(void *state, int index);
const char *wpCharaInputStateGetDir(void *state);
int wpCharaInputStateCall(int index);
char *wpCharaInputApplyLocaleSuffix(CharaInputState *state, char *text);
int wpCharaGetInputStateWord();
int wpCharaGetInputStateFlag();
unsigned char *wpCharaTouchInputState();
int wpCharaIncrementInputCounter();

int wpCharaMotSetByName(void *object, const char *name, int repeatCount);
int wpCharaMotPlayByName(void *motCtrl, const char *name, int loop, int frame);
int wpCharaMotStop(void *object);
int wpCharaMotIsPlaying(void *object);
int wpCharaMotSetTime(void *object, float time);
int wpCharaMotResume(void *object);
int wpCharaMotPlayReverse(void *object);
int wpCharaMotPlayForwardFrames(void *object, unsigned int frames);
int wpCharaMotPlayReverseFrames(void *object, unsigned int frames);
int wpCharaMotPause(void *object);
int wpCharaMotIsActive(void *object);

int wpCharaAnimPlayerInit(void *player, void *source, void *channel, int repeat);
int wpCharaAnimPlayerClear(void *player);

void wpCharaSubObjectReset(void *subObject);
void *wpCharaSubSetPair(void *subObject, unsigned int first, unsigned int second);
unsigned int wpCharaNextRandom();
int wpCharaSubBegin(void *subObject, int count);
int wpCharaSubEnd(void *subObject, int count);

unsigned short *wpCharaInitSizePair(unsigned short *result);
unsigned int *wpCharaInitObjectStateBlock(unsigned int *block);
unsigned int *wpCharaInitObjectStateBlockAlt(unsigned int *block);
int wpCharaTopMenuBgmSetVolume(void *state, float volume);
int wpCharaTopMenuBgmFadeOut(void *state, float target, float fadeTime);

int wpCharaSubGetState(void *subObject, CharaSubTrackBounds *bounds, int back);
int wpCharaMotFindIndex(void *object, const char *name);
unsigned int wpCharaMotInitData(void *object, void *buffer, unsigned int bufferSize,
				const CharaMotDataHeader *header, unsigned int extra);
int wpCharaRegisterMotData(void *object, const char *path, const char *key);
int wpCharaFindMotIndexByName(void *object, const char *name);
unsigned int *wpCharaInitAppObjectSubFields(unsigned int *result, unsigned int value);
int wpCharaShaderPatcherService(void *object, int argA, int argB);
int wpCharaShaderPatcherCall(int argA, int argB);
int wpCharaDisplayAuxInitSlot(unsigned int *out, int arg);
int wpCharaDisplayAuxReleaseSlot(unsigned int *slot);
void wpCharaInitAppObjectCSubB(void *dest);
void *wpCharaAllocAlignedByHeapIndex(unsigned int alignment, unsigned int size, int heapIndex);
void wpCharaFreeObject(void *ptr, void *unused);
int wpCharaResetMotCtrl(void *object);
int wpCharaResetMotCtrlAlt(void *object);
int wpCharaInitMotCtrl(void *object, const char *name);

int wpCharaSetupNarrationSound(void);
void wpCharaStopNarrationSound(void);
int wpCharaSetupCommonDialog(void);

int wpCharaTrophyInitialize(CharaTrophyRequestState *state);
int wpCharaNpInitialize(CharaTrophyRequestState *state);

const int *wpCharaInitSavedataState(CharaInputState *state, unsigned char direct);
CharaSavedataState *wpCharaSavedataInit(CharaSavedataState *state);
int wpCharaSavedataSave(CharaSavedataState *state, unsigned char direct);
int wpCharaSavedataRequest(CharaSavedataState *state, unsigned char direct);

void wpCharaSetBasePathStorages(const char *soundBasePath, const char *resourceBasePath);
void *wpCharaLoadResource(const char *name, int mode);
unsigned int *wpCharaInitResourceSpan(WpCharaManagerSpan *span, const unsigned int *counts);

int wpCharaInitManagerShaders(CharaManagerStorage *manager);
void wpCharaLoadGxtTexture(const char *path, WpModelTexture *texture);
void *wpCharaGetGlobalState();
