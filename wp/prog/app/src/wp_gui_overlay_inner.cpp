#include "wp_neon_const.h"
#include <stdint.h>
#include <vectormath.h>

using namespace sce::Vectormath::Simd::Aos;

static Vector3 s_cubeAxis0(0.0f, 0.0f, 1.0f);
static Vector3 s_cubeAxis1(0.0f, -1.0f, 0.0f);
static Vector3 s_cubeAxis2(1.0f, 0.0f, 0.0f);
static Vector3 s_cubeAxis3(0.0f, 1.0f, 0.0f);
static Vector3 s_cubeAxis4(-1.0f, 0.0f, 0.0f);
static Vector3 s_cubeAxis5(0.0f, 0.0f, -1.0f);

static Matrix4 s_faceTransform0(
	Vector4(1.1177886f, 0.0f, 0.0f, 0.0f),
	Vector4(0.0f, 0.360577f, 0.0f, 0.0f),
	Vector4(0.0f, 0.0f, 0.0f, 0.0f),
	Vector4(-0.390625f, -8.203125f, 0.0f, 1.0f));

static Matrix4 s_faceTransform1(
	Vector4(-0.3245193f, -0.0f, 0.0f, 0.0f),
	Vector4(-0.0f, 0.3245193f, 0.0f, 0.0f),
	Vector4(0.0f, 0.0f, 0.0f, 0.0f),
	Vector4(9.765625f, 7.03125f, 0.0f, 1.0f));

static Matrix4 s_faceTransform2(
	Vector4(0.3245193f, 0.0f, 0.0f, 0.0f),
	Vector4(0.0f, 0.3245193f, 0.0f, 0.0f),
	Vector4(0.0f, 0.0f, 0.0f, 0.0f),
	Vector4(-10.546875f, 7.03125f, 0.0f, 1.0f));

extern void wpGuiOverlayLayerFlush(void *holderPtr);

/* 0x81073744 */
__attribute__((noinline)) void wpGuiOverlayDrawIfVisible(void *innerPtr)
{
	uint8_t *inner = static_cast<uint8_t *>(innerPtr);
	if (inner[0xA8E] != 0)
		wpGuiOverlayLayerFlush(*reinterpret_cast<void **>(inner + 0xA88));
}
