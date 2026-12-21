#pragma once

#include <stdint.h>
#include <deque>
#include <map>
#include <vector>

#include "app_scene.h"
#include "chara.h"
#include "menu.h"
#include "model_resources.h"
#include "render_system.h"
#include "wp_camera.h"
#include "wp_timer.h"

struct __attribute__((aligned(8))) CSlidePiece {
	void updateBounce(float x, float y, float size);

	CharaObject m_objs[3];
	float m_wrapX;
	uint32_t m_padX;
	float m_wrapY;
	uint32_t m_padY;
	float m_edgeX;
	uint32_t m_padEdgeX;
	float m_edgeY;
	uint32_t m_padEdgeY;
};

struct __attribute__((aligned(8))) CSlideEffect {
	CSlideEffect();
	~CSlideEffect();
	void load(const char *name, WpCamera *camera, unsigned int *flags, int mode, float scale);
	void setPosition(float x, float y, float z);
	void release();
	void update();

	WpCamera *m_camera;
	uint32_t m_camPad;
	CharaObject m_model;
	uint8_t m_loaded;
	uint8_t m_enabled;
	uint8_t m_statePad[2];
	float m_rectX;
	float m_rectY;
	float m_rectW;
	float m_rectH;
	std::map<int, bool> m_map;
	uint8_t m_activeFlag;
	uint8_t m_tailPad[3];
};

struct CSlidePuzzleBoard {
	CSlidePuzzleBoard();
	~CSlidePuzzleBoard();
	void initBorderPieces(WpCamera *camera);
	void load(WpCamera *camera);
	void release();

	CSlidePiece m_smallPieces[9];
	CSlidePiece m_bigPieces[16];
	CharaObject m_centerFrames[4];
	CharaObject m_extraFrames[6];
	CharaObject m_borderL;
	CharaObject m_borderR;
	CharaObject m_borderTop;
	CharaObject m_borderBottom;
	CSlideEffect m_effects[10];
	WpMenuDigitBank *m_digitBank;
	SceGxmTexture *m_pieceTex[2];
	uint32_t m_pieceTexPad[2];
	void *m_pieceTexData[2];
	uint8_t m_boardTail[8];
};

class CSlideSeq;
struct CSlideFlipTarget;

class CSlideStateBase {
public:
	virtual ~CSlideStateBase() {}
	virtual void onEnter() = 0;
	virtual void onPause() = 0;
	virtual void render() = 0;
	virtual void drawTimer(GxmCmdBuffer *cmd) = 0;
	virtual void update() = 0;
	virtual void updateTimer() {}
};

/* vtable 0x81223d3c (0x20 bytes) */
class CSlideStateClear : public CSlideStateBase {
public:
	CSlideStateClear(CSlideSeq *seq);
	virtual ~CSlideStateClear() {}
	virtual void onEnter();
	virtual void onPause();
	virtual void render();
	virtual void drawTimer(GxmCmdBuffer *cmd) {}
	virtual void update();
	virtual void updateTimer();

	CSlideSeq *m_seq;
	uint8_t *m_stage;
	std::vector<CSlideFlipTarget *> m_targets;
	int m_narrationState;
};

/* vtable 0x81223d14 (0xC4 bytes) */
class CSlideStateTitle : public CSlideStateBase {
public:
	CSlideStateTitle(CSlideSeq *seq, bool isAlt);
	virtual ~CSlideStateTitle() {}
	virtual void onEnter();
	virtual void onPause();
	virtual void render();
	virtual void drawTimer(GxmCmdBuffer *cmd) {}
	virtual void update();
	virtual void updateTimer();

	void setCameraMode(int mode);

	CSlideSeq *m_seq;
	uint8_t *m_stage;
	uint8_t m_camState[0x7C];
	int *m_camModePtr;
	uint32_t m_reserved;
	int m_savedDifficulty;
	int m_stateFlag;
	CSlideEffect *m_effectPhoto;
	CSlideEffect *m_effectOutCam;
	CSlideEffect *m_effectInCam;
	int m_step;
	float m_stepTimer;
	std::vector<CSlideFlipTarget *> m_targets;
	int m_narrationState;
	bool m_isAlt;
};

struct CSlideHintEvent {
	int m_kind;
	int m_index;
	int m_dir;
	uint8_t m_flagA;
	uint8_t m_flagB;
	uint8_t m_pad[2];
};

struct CSlideFlipAnim;

struct CSlideBoardHolder {
	~CSlideBoardHolder();
	CSlideSeq *m_seq;
	std::vector<CSlideFlipTarget *> m_targets;
	CSlideFlipAnim *m_flipAnim;

	void build(bool flipA, bool flipB);
};

extern void wpCharaInitAppObjectCSubB(void *obj);

struct CSlideSubB {
	CSlideSubB() { wpCharaInitAppObjectCSubB(this); }
	~CSlideSubB() {
		if (m_first != NULL)
			operator delete(m_first);
		m_first = NULL;
		m_last = NULL;
		m_end = NULL;
	}
	uint32_t m_allocPad;
	void **m_first;
	void **m_last;
	void **m_end;
	uint32_t m_tail;
};

/* vtable 0x81223d64 (0x108 bytes) */
class CSlideStatePlay : public CSlideStateBase {
public:
	CSlideStatePlay(CSlideSeq *seq, int difficulty, int subMode);
	virtual ~CSlideStatePlay() {}
	virtual void onEnter();
	virtual void onPause();
	virtual void render();
	virtual void drawTimer(GxmCmdBuffer *cmd);
	virtual void update();
	virtual void updateTimer();

	int stepGridIndex(int index, int dir, int count, bool wrapRow, bool wrapCol);
	int tryGrabPiece(const WpVec4 &worldPos);
	void updateTouch();
	void updateIdleFlip();
	void updateMoves();
	void dragUpdate(const WpVec4 &pos, bool released);
	void stepPieceAnim(float dt);
	int introStep();
	void shuffle();
	void swapLine(int startCell, int dir, int steps, int runLen);
	void initGrid();

	CSlideSeq *m_seq;
	uint8_t *m_stage;
	WpTimer m_timer;
	uint64_t m_elapsedTime;
	CSlidePiece *m_pieces;
	float m_cellSize;
	float m_originX;
	float m_originZ;
	int m_gridSize;
	CSlideEffect *m_effectHint;
	CSlideEffect *m_effectBack;
	CSlideSubB m_subB;
	int m_playState;
	int m_difficulty;
	int m_subMode;
	unsigned int m_totalCells;
	std::vector<int> m_boardIndices;
	int m_pieceCount;
	int m_dragTouchId;
	WpVec4 m_dragStart;
	WpVec4 m_dragCurr;
	int m_dragCell;
	int m_dragDir;
	int m_dragLockDir;
	float m_dragMoved;
	float m_dragSteps;
	int m_introPhase;
	float m_introTimer;
	int m_startFrames;
	int m_clearFrames;
	uint8_t m_flipA;
	uint8_t m_flipB;
	uint8_t m_flipPad[2];
	unsigned int m_idleFrames;
	CSlideBoardHolder *m_holder;
	std::deque<CSlideHintEvent> m_hintQueue;
	uint32_t m_tailFlag;
};

int wpSlideGetTileKind(unsigned int row, unsigned int col, int mode);

struct CSlideFlipTarget {
	virtual ~CSlideFlipTarget() {}
	virtual void reserveSlot() = 0;
	virtual void onFinish() = 0;
	virtual void step(float dt) = 0;
};

struct CSlideFlipAnim {
	CSlideFlipAnim(int axis, float duration, float delayStep);
	~CSlideFlipAnim();
	void applyFlipD(CharaObject *obj);
	void applyFlipB(CharaObject *obj);
	int update(float dt);
	void addOwned(CSlideFlipTarget *target);
	void addGroupA(CharaObject *obj);
	void addGroupB(CharaObject *obj);
	void addGroupC(CharaObject *obj);
	void addGroupD(CharaObject *obj);

	int m_axis;
	float m_duration;
	float m_delayStep;
	float m_elapsed;
	uint8_t m_done;
	uint8_t m_pad[3];
	std::vector<CSlideFlipTarget *> m_ownedTargets;
	std::vector<CSlideFlipTarget *> m_groupA;
	std::vector<CSlideFlipTarget *> m_groupB;
	std::vector<CSlideFlipTarget *> m_groupC;
	std::vector<CSlideFlipTarget *> m_groupD;
};

/* Welcome Park "Snap Slide" (slide / sp_app2) minigame scene (0x46660 bytes). */
class CSlideSeq : public WpAppSceneBase {
public:
	CSlideSeq();
	virtual ~CSlideSeq();
	virtual void onEnter();
	virtual void onExit();
	virtual void onPause();
	virtual WpAppSceneBase *update();
	virtual int render();

	void switchState(int state);
	void resetFlipAnim(int axis, float duration, float delayStep)
	{
		if (m_flipAnim != NULL)
			delete m_flipAnim;
		m_flipAnim = NULL;
		m_flipAnim = new CSlideFlipAnim(axis, duration, delayStep);
	}

	WpModelDefineList m_modelDefs;
	uint32_t m_modelPad;
	CSlidePuzzleBoard m_stage;
	RenderSystem m_renderSys;
	WpCamera m_camera;
	CSlideStateBase *m_subState;
	uint32_t m_state;
	uint32_t m_initA;
	uint32_t m_initB;
	std::vector<CSlideStateBase *> m_history;
	CSlideFlipAnim *m_flipAnim;
	uint32_t m_flagA;
	uint32_t m_flagB;
	uint32_t m_flagC;
	uint32_t m_flagD;
	uint32_t m_flagE;
	uint32_t m_flagF;
	void *m_quadDraw;
};
