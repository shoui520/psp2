#pragma once

#include <stddef.h>
#include <stdint.h>

struct WpFadeState {
	int m_value;
	int m_mode;
	int m_reserved[4];
};

extern void wpFadeStateInit(WpFadeState *state);

class WpAppSceneBase {
public:
	virtual ~WpAppSceneBase();
	virtual void onEnter() = 0;
	virtual void onExit();
	virtual void onPause() = 0;
	virtual WpAppSceneBase *update() = 0;
	virtual int render() = 0;
	virtual int isFinished();
};

class WpAppMainMenuScene : public WpAppSceneBase {
public:
	WpAppMainMenuScene()
	{
		m_bgTexture = 0;
		m_bgFlag = 0;
		wpFadeStateInit(&m_fade);
		m_subA = NULL;
		m_subB = NULL;
		m_done = 0;
	}
	virtual ~WpAppMainMenuScene();
	virtual void onEnter();
	virtual void onPause();
	virtual WpAppSceneBase *update();
	virtual int render();

	unsigned int m_bgTexture;
	unsigned char m_bgFlag;
	unsigned char m_bgPad[3];
	WpFadeState m_fade;
	void *m_subA;
	void *m_subB;
	unsigned char m_done;
};

class WpAppBootScene : public WpAppSceneBase {
public:
	virtual ~WpAppBootScene();
	virtual void onEnter();
	virtual void onPause();
	virtual WpAppSceneBase *update();
	virtual int render();

	int m_inputButton;
	int m_inputReserved;
	int m_inputEvent;
	int m_inputState[2];
	unsigned char m_showingHint;
	unsigned char m_done;
};
