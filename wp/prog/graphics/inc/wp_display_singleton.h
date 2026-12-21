#pragma once

#include "display_buffers_psp2.h"
#include <new>
#include <stdint.h>

extern unsigned int *wpCharaInitObjectStateBlockAlt(unsigned int *dst);
extern "C" void _ZN18DisplayBuffersPsp2C2Ev(void *self);

struct WpDisplaySingletonBox {
	uint8_t m_display[sizeof(DisplayBuffersPsp2)];
	uint8_t m_colorA[3][sizeof(ColorSurfacePsp2)];
	uint8_t m_colorB[3][sizeof(ColorSurfacePsp2)];
	uint8_t m_depthA[sizeof(DepthStencilSurfacePsp2)];
	uint8_t m_depthB[sizeof(DepthStencilSurfacePsp2)];
	unsigned int m_stateBlock[82];

	WpDisplaySingletonBox()
	{
		_ZN18DisplayBuffersPsp2C2Ev(m_display);
		for (int i = 0; i < 3; ++i) {
			ColorSurfacePsp2 *s = reinterpret_cast<ColorSurfacePsp2 *>(m_colorA[i]);
			s->SurfacePsp2::clear();
			s->clear();
		}
		for (int i = 0; i < 3; ++i) {
			ColorSurfacePsp2 *s = reinterpret_cast<ColorSurfacePsp2 *>(m_colorB[i]);
			s->SurfacePsp2::clear();
			s->clear();
		}
		DepthStencilSurfacePsp2 *dA = reinterpret_cast<DepthStencilSurfacePsp2 *>(m_depthA);
		dA->SurfacePsp2::clear();
		dA->clear();
		DepthStencilSurfacePsp2 *dB = reinterpret_cast<DepthStencilSurfacePsp2 *>(m_depthB);
		dB->SurfacePsp2::clear();
		dB->clear();
		wpCharaInitObjectStateBlockAlt(m_stateBlock);
	}
};

template <typename T>
struct WpDisplaySingletonHolder {
	static T &instance()
	{
		static T s_instance;
		return s_instance;
	}
	static T &s_ref;
};

template <typename T>
T &WpDisplaySingletonHolder<T>::s_ref = WpDisplaySingletonHolder<T>::instance();

static WpDisplaySingletonBox &s_wpDisplaySingletonRef =
	WpDisplaySingletonHolder<WpDisplaySingletonBox>::s_ref;
