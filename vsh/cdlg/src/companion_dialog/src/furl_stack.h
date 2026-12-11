/*
 * SceCompanionDialogPlugin: FurlStack page-furling widget stack controller
 * (0x8100BA40..0x8100C764).
 */
#ifndef COMPANION_FURL_STACK_H
#define COMPANION_FURL_STACK_H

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

struct FurlLayerParam {
	float offsetX;
	float offsetZ;
	float rotY;
	float alpha;
};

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
	/* app_settings' copy only (FURL_STACK_REMOVE) */
	void Remove(paf::ui::Widget *widget);
	void Clear();
	SceSize GetCount() const;
	paf::ui::Widget *GetWidget(SceUInt32 index) const;
	void SetLayerParam(SceUInt32 layerIdx, float offsetX, float rotY, float alpha);
	void SetAnimDuration(float durationMs);
	void SetUseOverlay(bool useOverlay);

private:
	void RemoveEntry(paf::vector<FurlStackEntry>::iterator it, bool destroying);
	static void AnimateWidget(paf::ui::Widget *widget, const paf::math::v4 &pos,
		const paf::math::quaternion &quat, float alpha, float durationMs);
	static void OnWidgetDestroyed(paf::ui::Widget *widget, void *userData);
	static void OnOverlayButtonEvent(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);

protected:
	/* app_settings' page frame empties the entries before the base destructor animates them */
	paf::vector<FurlStackEntry> m_entries;
	FurlLayerParam m_layers[3];
	FurlStackNotifyCallback m_notifyCb;
	void *m_notifyUserData;
	float m_animDurationMs;
	bool m_useOverlay;
};

#endif /* COMPANION_FURL_STACK_H */
