#pragma once

#include "display_buffers_psp2.h"
#include <stdint.h>

extern unsigned int *wpCharaInitObjectStateBlockAlt(unsigned int *dst);
extern "C" {
void _ZN18DisplayBuffersPsp2C1Ev(void *self);
void _ZN23ColorDisplayBuffersPsp2D1Ev(void *self);
extern void *_ZTV23ColorDisplayBuffersPsp2[];
extern void *_ZTV11SurfacePsp2[];
extern void *_ZTV16ColorSurfacePsp2[];
extern void *_ZTV23DepthStencilSurfacePsp2[];
int __aeabi_atexit(void *obj, void (*dtor)(void *), void *dso_handle);
extern void *__dso_handle;
}

struct WpDisplaySingletonBox {
	uint8_t m_display[0x88];
	uint8_t m_colorA[3][sizeof(ColorSurfacePsp2)];
	uint8_t m_colorB[3][sizeof(ColorSurfacePsp2)];
	uint8_t m_depthA[sizeof(DepthStencilSurfacePsp2)];
	uint8_t m_depthB[sizeof(DepthStencilSurfacePsp2)];
	uint8_t m_notifPad[0x18];
	unsigned int m_stateBlock[82];

	WpDisplaySingletonBox()
	{
		_ZN18DisplayBuffersPsp2C1Ev(m_display);
		*reinterpret_cast<void **>(m_display) = &_ZTV23ColorDisplayBuffersPsp2[2];
		for (int i = 0; i < 3; ++i) {
			ColorSurfacePsp2 *s = reinterpret_cast<ColorSurfacePsp2 *>(m_colorA[i]);
			*reinterpret_cast<void **>(s) = &_ZTV11SurfacePsp2[2];
			s->SurfacePsp2::clear();
			*reinterpret_cast<void **>(s) = &_ZTV16ColorSurfacePsp2[2];
			s->ColorSurfacePsp2::clear();
		}
		for (int i = 0; i < 3; ++i) {
			ColorSurfacePsp2 *s = reinterpret_cast<ColorSurfacePsp2 *>(m_colorB[i]);
			*reinterpret_cast<void **>(s) = &_ZTV11SurfacePsp2[2];
			s->SurfacePsp2::clear();
			*reinterpret_cast<void **>(s) = &_ZTV16ColorSurfacePsp2[2];
			s->ColorSurfacePsp2::clear();
		}
		DepthStencilSurfacePsp2 *dA = reinterpret_cast<DepthStencilSurfacePsp2 *>(m_depthA);
		*reinterpret_cast<void **>(dA) = &_ZTV11SurfacePsp2[2];
		dA->SurfacePsp2::clear();
		*reinterpret_cast<void **>(dA) = &_ZTV23DepthStencilSurfacePsp2[2];
		dA->DepthStencilSurfacePsp2::clear();
		DepthStencilSurfacePsp2 *dB = reinterpret_cast<DepthStencilSurfacePsp2 *>(m_depthB);
		*reinterpret_cast<void **>(dB) = &_ZTV11SurfacePsp2[2];
		dB->SurfacePsp2::clear();
		*reinterpret_cast<void **>(dB) = &_ZTV23DepthStencilSurfacePsp2[2];
		dB->DepthStencilSurfacePsp2::clear();
		wpCharaInitObjectStateBlockAlt(m_stateBlock);
		__aeabi_atexit(this, _ZN23ColorDisplayBuffersPsp2D1Ev, &__dso_handle);
	}
};

template <typename T>
struct WpDisplaySingletonHolder {
	static T &instance()
	{
		static T s_instance;
		return s_instance;
	}
};

struct WpDisplaySingletonTrigger {
	WpDisplaySingletonTrigger()
	{
		WpDisplaySingletonHolder<WpDisplaySingletonBox>::instance();
	}
};

static WpDisplaySingletonTrigger s_wpDisplaySingletonRef;
