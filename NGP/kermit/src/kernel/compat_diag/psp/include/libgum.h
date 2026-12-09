/*
 * Self-contained PSP SDK libgum header compatibility layer for ePSP MIPS light.prx.
 * Maps Sony PSP SDK libgum signatures (radians for Perspective, explicit matrix stack)
 * onto pspdev libpspgum.
 */

#ifndef NGP_KERMIT_PSP_LIBGUM_H
#define NGP_KERMIT_PSP_LIBGUM_H

#include <pspgum.h>

static inline void sceGumSetMatrixStackCompat(ScePspFMatrix4 *stack, int proj,
					      int view, int world, int tex)
{
	(void)stack;
	(void)proj;
	(void)view;
	(void)world;
	(void)tex;
}

static inline void sceGumPerspectiveCompat(float fovyRad, float aspect,
					   float nearClip, float farClip)
{
	sceGumPerspective(fovyRad * (180.0f / 3.14159265358979323846f),
			  aspect, nearClip, farClip);
}

#define sceGumSetMatrixStack(stack, p, v, w, t) \
	sceGumSetMatrixStackCompat((stack), (p), (v), (w), (t))
#define sceGumPerspective(fovy, aspect, nearClip, farClip) \
	sceGumPerspectiveCompat((fovy), (aspect), (nearClip), (farClip))

#endif /* NGP_KERMIT_PSP_LIBGUM_H */
