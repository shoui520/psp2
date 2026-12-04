/*
 * SceCompanionDialogPlugin: FurlStack page-furling widget stack controller.
 */
#ifndef COMPANION_FURL_STACK_H
#define COMPANION_FURL_STACK_H

#include <scetypes.h>
#include <std/vector>
#include <math/ngp/v4.h>
#include <math/ngp/quaternion.h>
#include <widget/core/widget.h>

enum FurlLayerState {
	FURL_STATE_TOP = 0,
	FURL_STATE_SECOND = 1,
	FURL_STATE_BACKGROUND = 2
};

struct FurlStackEntry {
	FurlStackEntry()
		: widget(0)
		, alignGuard(0)
		, initialPos(0.0f, 0.0f, 0.0f, 0.0f)
		, initialRot()
		, initialAlpha(1.0f)
		, savedAnchorX(0)
		, furlPos(0.0f, 0.0f, 0.0f, 0.0f)
		, layerState(FURL_STATE_TOP)
		, tailGuard(0)
	{
	}
	explicit FurlStackEntry(paf::ui::Widget *targetWidget);

	paf::ui::Widget *widget;
	SceUInt32 alignGuard;
	paf::math::v4 initialPos;
	paf::math::quaternion initialRot;
	float initialAlpha;
	SceUInt32 savedAnchorX;
	paf::math::v4 furlPos;
	SceInt32 layerState;
	SceUInt32 tailGuard;
};

typedef void (*FurlStackNotifyCallback)(class FurlStack *stack, void *userData);

class FurlStack {
public:
	explicit FurlStack(bool useOverlay);
	virtual ~FurlStack();

	virtual void OnOverlayClicked();
	virtual void Layout(bool immediate);

	void Push(paf::ui::Widget *widget);
	void Pop();
	void Clear();
	void SetNotifyCallback(FurlStackNotifyCallback cb, void *userData);

private:
	void RemoveEntry(paf::vector<FurlStackEntry>::iterator it, bool destroying);
	static void AnimateWidget(paf::ui::Widget *widget, const paf::math::v4 &pos,
		const paf::math::quaternion &rot, float alpha, float durationMs);
	static void OnWidgetDestroyed(paf::ui::Widget *widget, void *userData);
	static void OnOverlayButtonEvent(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);

	paf::vector<FurlStackEntry> m_entries;
	SceUInt32 m_alignGuard;
	float m_enterOffsetX;
	float m_enterOffsetY;
	float m_enterRotY;
	float m_enterRotZ;
	float m_secondOffsetX;
	float m_secondOffsetY;
	float m_secondRotY;
	float m_secondAlpha;
	float m_bgOffsetX;
	float m_bgOffsetY;
	float m_bgRotY;
	float m_bgAlpha;
	FurlStackNotifyCallback m_notifyCb;
	void *m_notifyUserData;
	float m_overlayFadeMs;
	bool m_useOverlay;
};

#endif /* COMPANION_FURL_STACK_H */
