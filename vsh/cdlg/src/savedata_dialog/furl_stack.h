/*
 * SceSaveDataDialogPlugin: FurlStack page-furling widget stack controller
 * (0x810129E4..0x81013724).
 */
#ifndef SAVEDATA_FURL_STACK_H
#define SAVEDATA_FURL_STACK_H

#include <scetypes.h>
#include <std/vector>
#include <math/math.h>
#include <widget/core/widget.h>

enum FurlLayerState {
	FURL_STATE_TOP = 0,
	FURL_STATE_SECOND = 1,
	FURL_STATE_BACKGROUND = 2
};

/* Captured widget state on the furl stack (72 bytes, 0x48). */
struct FurlStackEntry {
	FurlStackEntry(paf::ui::Widget *w);

	paf::ui::Widget *widget;
	paf::math::v4 initialPos;
	paf::math::quaternion initialQuat;
	float initialAlpha;
	SceUInt32 savedAlignX;
	paf::math::v4 furlPos;
	SceInt32 layerState;
};

PAF_VECTOR_NOINLINE_PUSH_BACK(FurlStackEntry, paf::allocator<FurlStackEntry>)

typedef void (*FurlStackNotifyCallback)(class FurlStack *stack, void *userData);

/*
 * 3D page-furling widget stack controller (84 bytes, 0x54).
 */
class FurlStack {
public:
	explicit FurlStack(bool useOverlay);
	virtual ~FurlStack();

	virtual void OnOverlayClicked();
	virtual void Layout(bool immediate);

	void Push(paf::ui::Widget *widget);
	paf::ui::Widget *Pop();
	SceSize GetCount() const;
	paf::ui::Widget *GetWidget(SceSize index) const
	{
		return index < m_entries.size() ? m_entries[index].widget : NULL;
	}
	void SetUseOverlay(bool useOverlay);
#ifdef FURL_STACK_OUTLINE_NOTIFY
	void SetNotifyCallback(FurlStackNotifyCallback cb, void *userData);
#else
	void SetNotifyCallback(FurlStackNotifyCallback cb, void *userData)
	{
		m_notifyCb = cb;
		m_notifyUserData = userData;
	}
#endif

private:
	void RemoveEntry(paf::vector<FurlStackEntry>::iterator it, bool destroying);
	static void AnimateWidget(paf::ui::Widget *widget, const paf::math::v4 &pos,
		const paf::math::quaternion &quat, float alpha, float durationMs);
	static void OnWidgetDestroyed(paf::ui::Widget *widget, void *userData);
	static void OnOverlayButtonEvent(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);

	paf::vector<FurlStackEntry> m_entries;
	float m_enterOffsetX;
	float m_enterOffsetZ;
	float m_enterRotY;
	float m_enterAlpha;
	float m_secondOffsetX;
	float m_secondOffsetZ;
	float m_secondRotY;
	float m_secondAlpha;
	float m_bgOffsetX;
	float m_bgOffsetZ;
	float m_bgRotY;
	float m_bgAlpha;
	FurlStackNotifyCallback m_notifyCb;
	void *m_notifyUserData;
	float m_animDurationMs;
	bool m_useOverlay;
};

#endif /* SAVEDATA_FURL_STACK_H */
