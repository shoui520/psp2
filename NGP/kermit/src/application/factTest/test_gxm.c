/*
 * NGP/kermit/src/application/factTest/test_gxm.c
 *
 * "oriduru" 1,000-crane GXM 3D stress renderer, 4x4 matrix/camera/stack math,
 * and Jig GXM load start/stop command handlers for Sony's SDK 4.00
 * PlayStation Vita factory test application.
 */

#include "factTest.h"
#include "shaders.h"

#define GXM_ERR_INVALID_ARG     ((int)0x80EE8401)
#define GXM_ERR_ALREADY_RUNNING ((int)0x80EE84C3)
#define GXM_ERR_ALREADY_STOPPED ((int)0x80EE84C4)

#define DISPLAY_WIDTH           960
#define DISPLAY_HEIGHT          544
#define DISPLAY_STRIDE          1024
#define DISPLAY_BUFFER_COUNT    3
#define MAX_CRANES              1000
#define ORIDURU_PART_COUNT      11
#define OVERDRAW_QUAD_COUNT     1500
#define MATRIX_STACK_MAX        4

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct ClearVertex {
	float x, y, z;
} ClearVertex;

typedef struct BasicVertex {
	float     x, y, z;
	SceUInt32 color;
} BasicVertex;

typedef struct OriduruVertex {
	float x, y, z;
	float nx, ny, nz;
} OriduruVertex;

typedef struct Quad2DVertex {
	float x, y, z;
	float u, v;
} Quad2DVertex;

typedef struct OriduruMeshPart {
	SceUInt32           indexCount;
	SceUInt32           vertexCount;
	const SceUInt16    *indices;
	const OriduruVertex *vertices;
	SceGxmPrimitiveType primitiveType;
} OriduruMeshPart;

typedef struct OriduruCrane {
	float     speed;
	float     phase;
	float     yawDeg;
	float     posX;
	float     posY;
	float     posZ;
	SceUInt32 color;
} OriduruCrane;

typedef struct DisplayCallbackData {
	void *addr;
} DisplayCallbackData;

typedef struct DbgFontFbInfo {
	void     *base;
	SceUInt32 pitch;
	SceUInt32 pixelformat;
	SceUInt32 width;
	SceUInt32 height;
} DbgFontFbInfo;

/* ---- Oriduru Origami Crane Geometry (6 unique VBs, 11 parts) ---- */

static const OriduruVertex s_oriduruVbLeftWing[5] = {
	{ -1.3f,  0.0f,     3.0f,    0.521904f, 0.853004f, 0.0f },
	{ -1.3f,  0.0f,    -3.0f,    0.521904f, 0.853004f, 0.0f },
	{ -3.2f,  1.1625f,  2.625f,  0.404986f, 0.914323f, 0.0f },
	{ -3.2f,  1.1625f, -2.625f,  0.404986f, 0.914323f, 0.0f },
	{ -10.5f, 3.3f,     0.0f,    0.28101f,  0.959705f, 0.0f }
};

static const OriduruVertex s_oriduruVbRightWing[5] = {
	{  1.3f,  0.0f,    -3.0f,   -0.521904f, 0.853004f, 0.0f },
	{  1.3f,  0.0f,     3.0f,   -0.521904f, 0.853004f, 0.0f },
	{  3.2f,  1.1625f, -2.625f, -0.404986f, 0.914323f, 0.0f },
	{  3.2f,  1.1625f,  2.625f, -0.404986f, 0.914323f, 0.0f },
	{  10.5f, 3.3f,     0.0f,   -0.28101f,  0.959705f, 0.0f }
};

static const OriduruVertex s_oriduruVbTail[6] = {
	{  0.4f, -1.9f,  2.0f,  0.976159f, 0.126722f, -0.176223f },
	{  0.0f, -1.6f,  0.0f,  0.976159f, 0.126722f, -0.176223f },
	{  0.0f,  7.3f,  6.4f,  0.976159f, 0.126722f, -0.176223f },
	{  0.0f, -1.6f,  0.0f, -0.976159f, 0.126722f, -0.176223f },
	{ -0.4f, -1.9f,  2.0f, -0.976159f, 0.126722f, -0.176223f },
	{  0.0f,  7.3f,  6.4f, -0.976159f, 0.126722f, -0.176223f }
};

static const OriduruVertex s_oriduruVbHead[6] = {
	{  0.0f,       4.2f, -4.0f, -0.989413f, -0.143154f, 0.023859f },
	{ -0.154331f,  5.0f, -5.6f, -0.989413f, -0.143154f, 0.023859f },
	{  0.0f,       3.6f, -7.6f, -0.989413f, -0.143154f, 0.023859f },
	{  0.154331f,  5.0f, -5.6f,  0.989413f, -0.143154f, 0.023859f },
	{  0.0f,       4.2f, -4.0f,  0.989413f, -0.143154f, 0.023859f },
	{  0.0f,       3.6f, -7.6f,  0.989413f, -0.143154f, 0.023859f }
};

static const OriduruVertex s_oriduruVbBody[35] = {
	{  0.426651f,  1.397406f,  2.0f,  0.508442f,  0.846056f,  0.160241f },
	{  0.426651f,  1.397406f, -2.0f,  0.508442f,  0.846056f, -0.160241f },
	{  0.0f,       2.0076f,    0.0f,  0.0f,       1.0f,       0.0f      },
	{  1.299999f,  0.0f,       3.0f,  0.719135f,  0.694871f,  0.0f      },
	{  1.299999f,  0.0f,      -3.0f,  0.719135f,  0.694871f,  0.0f      },
	{  0.775999f, -1.600001f,  0.0f,  0.479422f, -0.877584f,  0.0f      },
	{  0.4f,      -1.900001f, -2.0f,  0.479422f, -0.877584f,  0.0f      },
	{  1.299999f,  0.0f,      -3.0f,  0.838028f, -0.545628f,  0.0f      },
	{  1.299999f,  0.0f,       3.0f,  0.838028f, -0.545628f,  0.0f      },
	{  0.4f,      -1.900001f,  2.0f,  0.479422f, -0.877584f,  0.0f      },
	{  0.0f,      -1.607599f,  0.0f,  0.006334f, -0.99998f,   0.0f      },
	{ -0.4f,      -1.900001f,  2.0f, -0.479422f, -0.877584f,  0.0f      },
	{ -0.775999f, -1.600001f,  0.0f, -0.479422f, -0.877584f,  0.0f      },
	{ -0.4f,      -1.900001f, -2.0f, -0.479422f, -0.877584f,  0.0f      },
	{  0.0f,      -1.607599f,  0.0f, -0.006334f, -0.99998f,   0.0f      },
	{ -1.299999f,  0.0f,       3.0f, -0.838028f, -0.545628f,  0.0f      },
	{ -1.299999f,  0.0f,      -3.0f, -0.838028f, -0.545628f,  0.0f      },
	{ -1.299999f,  0.0f,      -3.0f, -0.719135f,  0.694871f,  0.0f      },
	{ -1.299999f,  0.0f,       3.0f, -0.719135f,  0.694871f,  0.0f      },
	{ -0.426651f,  1.397406f,  2.0f, -0.508442f,  0.846056f,  0.160241f },
	{ -0.426651f,  1.397406f, -2.0f, -0.508442f,  0.846056f, -0.160241f },
	{  0.426651f,  1.397406f, -2.0f, -0.301821f, -0.307093f, -0.902551f },
	{  0.0f,      -1.607599f,  0.0f,  0.0f,       0.009494f, -0.999955f },
	{ -0.426651f,  1.397406f, -2.0f,  0.301822f, -0.307093f, -0.902551f },
	{  1.299999f,  0.0f,      -3.0f, -0.72222f,   0.111157f, -0.682673f },
	{ -0.4f,      -1.900001f, -2.0f,  0.774627f,  0.409705f, -0.481761f },
	{ -1.299999f,  0.0f,      -3.0f,  0.72222f,   0.111157f, -0.682673f },
	{  0.0f,      -1.607599f,  0.0f,  0.0f,       0.009494f,  0.999955f },
	{  0.4f,      -1.900001f,  2.0f, -0.774627f,  0.409705f,  0.481762f },
	{  1.299999f,  0.0f,       3.0f, -0.72222f,   0.111157f,  0.682673f },
	{ -1.299999f,  0.0f,       3.0f,  0.72222f,   0.111157f,  0.682673f },
	{ -0.4f,      -1.900001f,  2.0f,  0.774627f,  0.409705f,  0.481762f },
	{  0.426651f,  1.397406f,  2.0f, -0.301821f, -0.307093f,  0.902551f },
	{ -0.426651f,  1.397406f,  2.0f,  0.301822f, -0.307093f,  0.902551f },
	{  0.4f,      -1.900001f, -2.0f, -0.774627f,  0.409705f, -0.481761f }
};

static const OriduruVertex s_oriduruVbNeck[8] = {
	{  0.154331f,  5.0f, -5.6f,  0.978709f, 0.119008f, 0.167231f },
	{  0.0f,       4.2f, -4.0f,  0.978709f, 0.119008f, 0.167231f },
	{  0.0f,      -1.6f,  0.0f,  0.978709f, 0.119008f, 0.167231f },
	{  0.4f,      -1.9f, -2.0f,  0.978709f, 0.119008f, 0.167231f },
	{  0.0f,       4.2f, -4.0f, -0.978709f, 0.119008f, 0.167231f },
	{ -0.154331f,  5.0f, -5.6f, -0.978709f, 0.119008f, 0.167231f },
	{ -0.4f,      -1.9f, -2.0f, -0.978709f, 0.119008f, 0.167231f },
	{  0.0f,      -1.6f,  0.0f, -0.978709f, 0.119008f, 0.167231f }
};

static const SceUInt16 s_oriduruIb0[12] = { 2, 0, 1, 3, 0, 2, 6, 4, 5, 7, 4, 6 };
static const SceUInt16 s_oriduruIb1[7]  = { 0, 1, 2, 20, 19, 17, 18 };
static const SceUInt16 s_oriduruIb2[6]  = { 14, 11, 13, 12, 16, 15 };
static const SceUInt16 s_oriduruIb3[5]  = { 7, 5, 6, 9, 10 };
static const SceUInt16 s_oriduruIb4[5]  = { 25, 26, 22, 23, 21 };
static const SceUInt16 s_oriduruIb5[5]  = { 28, 29, 27, 32, 33 };
static const SceUInt16 s_oriduruIb6[30] = {
	4, 1, 3, 3, 1, 0, 8, 5, 7, 9, 5, 8, 12, 11, 15,
	24, 22, 21, 19, 0, 2, 27, 30, 31, 34, 22, 24, 33, 30, 27
};
static const SceUInt16 s_oriduruIb7[6]  = { 0, 1, 2, 3, 4, 5 };
static const SceUInt16 s_oriduruIb8[6]  = { 0, 1, 2, 3, 4, 5 };
static const SceUInt16 s_oriduruIb9[5]  = { 0, 1, 2, 3, 4 };
static const SceUInt16 s_oriduruIb10[5] = { 0, 1, 2, 3, 4 };

static const OriduruMeshPart s_oriduruParts[ORIDURU_PART_COUNT] = {
	{ 12,  8, s_oriduruIb0,  s_oriduruVbNeck,      SCE_GXM_PRIMITIVE_TRIANGLES      },
	{  7, 35, s_oriduruIb1,  s_oriduruVbBody,      SCE_GXM_PRIMITIVE_TRIANGLE_STRIP },
	{  6, 35, s_oriduruIb2,  s_oriduruVbBody,      SCE_GXM_PRIMITIVE_TRIANGLE_STRIP },
	{  5, 35, s_oriduruIb3,  s_oriduruVbBody,      SCE_GXM_PRIMITIVE_TRIANGLE_STRIP },
	{  5, 35, s_oriduruIb4,  s_oriduruVbBody,      SCE_GXM_PRIMITIVE_TRIANGLE_STRIP },
	{  5, 35, s_oriduruIb5,  s_oriduruVbBody,      SCE_GXM_PRIMITIVE_TRIANGLE_STRIP },
	{ 30, 35, s_oriduruIb6,  s_oriduruVbBody,      SCE_GXM_PRIMITIVE_TRIANGLES      },
	{  6,  6, s_oriduruIb7,  s_oriduruVbHead,      SCE_GXM_PRIMITIVE_TRIANGLES      },
	{  6,  6, s_oriduruIb8,  s_oriduruVbTail,      SCE_GXM_PRIMITIVE_TRIANGLES      },
	{  5,  5, s_oriduruIb9,  s_oriduruVbRightWing, SCE_GXM_PRIMITIVE_TRIANGLE_STRIP },
	{  5,  5, s_oriduruIb10, s_oriduruVbLeftWing,  SCE_GXM_PRIMITIVE_TRIANGLE_STRIP }
};

/* ---- Static State ---- */

static SceUID   s_rtMemBlock = -1;
static SceUID   s_gxmMutex = -1;
static SceUInt8 s_gxmRunning = 1;
static SceUID   s_gxmThreadId = -1;

static float   *s_matStackBase = SCE_NULL;
static int      s_matStackTop = 0;
static int      s_matStackCapacity = 0;

static OriduruCrane s_cranes[MAX_CRANES];
static SceUInt32    s_overdrawTexSrc[128 * 128];

static void *s_contextHostMem = SCE_NULL;
static SceUID s_vdmRingUid = -1;
static SceUID s_vertexRingUid = -1;
static SceUID s_fragmentRingUid = -1;
static SceUID s_fragmentUsseRingUid = -1;
static SceGxmContext *s_gxmContext = SCE_NULL;
static SceGxmRenderTarget *s_renderTarget = SCE_NULL;

static SceGxmColorSurface s_displaySurface[DISPLAY_BUFFER_COUNT];
static SceUID             s_displayBufUid[DISPLAY_BUFFER_COUNT];
static void              *s_displayBufData[DISPLAY_BUFFER_COUNT];
static SceGxmSyncObject  *s_displaySync[DISPLAY_BUFFER_COUNT];
static SceUInt32          s_frontBufferIdx = 0;
static SceUInt32          s_backBufferIdx = 0;

static SceUID                   s_depthBufUid = -1;
static void                    *s_depthBufData = SCE_NULL;
static SceGxmDepthStencilSurface s_depthSurface;

static SceUID               s_patcherBufUid = -1;
static SceUID               s_patcherUsseUid = -1;
static SceGxmShaderPatcher *s_shaderPatcher = SCE_NULL;

static SceGxmShaderPatcherId s_clearVertId = SCE_NULL;
static SceGxmShaderPatcherId s_clearFragId = SCE_NULL;
static SceGxmShaderPatcherId s_basicVertId = SCE_NULL;
static SceGxmShaderPatcherId s_basicFragId = SCE_NULL;
static SceGxmShaderPatcherId s_oriduruVertId = SCE_NULL;
static SceGxmShaderPatcherId s_oriduruFragId = SCE_NULL;
static SceGxmShaderPatcherId s_quad2dVertId = SCE_NULL;
static SceGxmShaderPatcherId s_quad2dFragId = SCE_NULL;

/* Oriduru vertex & fragment uniform parameter handles */
static const SceGxmProgramParameter *s_vParamW;
static const SceGxmProgramParameter *s_vParamV;
static const SceGxmProgramParameter *s_vParamP;
static const SceGxmProgramParameter *s_vParamLpos;
static const SceGxmProgramParameter *s_vParamEpos;
static const SceGxmProgramParameter *s_vParamAc;
static const SceGxmProgramParameter *s_vParamLac;
static const SceGxmProgramParameter *s_vParamLdc;
static const SceGxmProgramParameter *s_vParamLsc;
static const SceGxmProgramParameter *s_vParamLka;
static const SceGxmProgramParameter *s_vParamLkb;
static const SceGxmProgramParameter *s_vParamLkc;
static const SceGxmProgramParameter *s_vParamMec;
static const SceGxmProgramParameter *s_vParamMac;
static const SceGxmProgramParameter *s_vParamMdc;
static const SceGxmProgramParameter *s_vParamMsc;
static const SceGxmProgramParameter *s_vParamMk;
static const SceGxmProgramParameter *s_vParamFzs;
static const SceGxmProgramParameter *s_vParamFze;

static const SceGxmProgramParameter *s_fParamLpos;
static const SceGxmProgramParameter *s_fParamEpos;
static const SceGxmProgramParameter *s_fParamAc;
static const SceGxmProgramParameter *s_fParamLac;
static const SceGxmProgramParameter *s_fParamLdc;
static const SceGxmProgramParameter *s_fParamLsc;
static const SceGxmProgramParameter *s_fParamLka;
static const SceGxmProgramParameter *s_fParamLkb;
static const SceGxmProgramParameter *s_fParamLkc;
static const SceGxmProgramParameter *s_fParamMec;
static const SceGxmProgramParameter *s_fParamMac;
static const SceGxmProgramParameter *s_fParamMdc;
static const SceGxmProgramParameter *s_fParamMsc;
static const SceGxmProgramParameter *s_fParamMk;
static const SceGxmProgramParameter *s_fParamFc;
static const SceGxmProgramParameter *s_fParamFge;
static const SceGxmProgramParameter *s_qParamTex;

static SceGxmVertexProgram   *s_clearVertProg = SCE_NULL;
static SceGxmFragmentProgram *s_clearFragProg = SCE_NULL;
static SceUID                 s_clearVertUid = -1;
static ClearVertex           *s_clearVertData = SCE_NULL;
static SceUID                 s_clearIdxUid = -1;
static SceUInt16             *s_clearIdxData = SCE_NULL;

static SceGxmVertexProgram   *s_basicVertProg = SCE_NULL;
static SceGxmFragmentProgram *s_basicFragProg = SCE_NULL;
static SceUID                 s_basicVertUid = -1;
static BasicVertex           *s_basicVertData = SCE_NULL;
static SceUID                 s_basicIdxUid = -1;
static SceUInt16             *s_basicIdxData = SCE_NULL;

static SceGxmVertexProgram   *s_oriduruVertProg = SCE_NULL;
static SceGxmFragmentProgram *s_oriduruFragProg = SCE_NULL;
static SceUID                 s_partVertUid[ORIDURU_PART_COUNT];
static void                  *s_partVertData[ORIDURU_PART_COUNT];
static SceUID                 s_partIdxUid[ORIDURU_PART_COUNT];
static void                  *s_partIdxData[ORIDURU_PART_COUNT];

static SceGxmVertexProgram   *s_quad2dVertProg = SCE_NULL;
static SceGxmFragmentProgram *s_quad2dFragProg = SCE_NULL;
static SceUID                 s_quad2dVertUid = -1;
static Quad2DVertex          *s_quad2dVertData = SCE_NULL;
static SceUID                 s_quad2dIdxUid = -1;
static SceUInt16             *s_quad2dIdxData = SCE_NULL;
static SceUID                 s_quad2dTexUid = -1;
static void                  *s_quad2dTexData = SCE_NULL;
static SceGxmTexture          s_quad2dTexture;
static float                  s_quad2dTexSize[2];

static float s_projMat[16];
static float s_viewMat[16];
static float s_matStackStorage[MATRIX_STACK_MAX * 16];
static float s_worldMat[16];

static float s_lightPos[4];
static float s_eyePos[4];
static float s_ambientColor[3];
static float s_lightAmbient[3];
static float s_lightDiffuse[3];
static float s_lightSpecular[3];
static float s_lightAttenA;
static float s_lightAttenB;
static float s_lightAttenC;
static float s_matEmissive[3];
static float s_matAmbient[3];
static float s_matDiffuse[3];
static float s_matSpecular[3];
static float s_matShininess;
static float s_fogStart;
static float s_fogEnd;
static float s_fogEnable;
static float s_fogColor[3];
static float s_sceneOffset[3];

/* ---- 4x4 Column-Major Matrix & Camera Helpers ---- */

static float *_mat4Mul(float *dst, const float *a, const float *b)
{
	float tmp[16];
	int col, row;

	for (col = 0; col < 4; ++col) {
		for (row = 0; row < 4; ++row) {
			tmp[col * 4 + row] =
				a[0 * 4 + row] * b[col * 4 + 0] +
				a[1 * 4 + row] * b[col * 4 + 1] +
				a[2 * 4 + row] * b[col * 4 + 2] +
				a[3 * 4 + row] * b[col * 4 + 3];
		}
	}
	memcpy(dst, tmp, sizeof(tmp));
	return dst;
}

static void _mat4Identity(float *m)
{
	memset(m, 0, sizeof(float) * 16);
	m[0]  = 1.0f;
	m[5]  = 1.0f;
	m[10] = 1.0f;
	m[15] = 1.0f;
}

static float *_mat4RotateX(float *m, float rad)
{
	float r[16];
	float s = sinf(rad);
	float c = cosf(rad);

	_mat4Identity(r);
	r[5]  = c;
	r[6]  = s;
	r[9]  = -s;
	r[10] = c;
	return _mat4Mul(m, m, r);
}

static float *_mat4RotateY(float *m, float rad)
{
	float r[16];
	float s = sinf(rad);
	float c = cosf(rad);

	_mat4Identity(r);
	r[0]  = c;
	r[2]  = -s;
	r[8]  = s;
	r[10] = c;
	return _mat4Mul(m, m, r);
}

static float *_mat4RotateZ(float *m, float rad)
{
	float r[16];
	float s = sinf(rad);
	float c = cosf(rad);

	_mat4Identity(r);
	r[0] = c;
	r[1] = s;
	r[4] = -s;
	r[5] = c;
	return _mat4Mul(m, m, r);
}

static float *_mat4Translate(float *m, const float *t)
{
	float tx = t[0], ty = t[1], tz = t[2];

	m[12] += m[0] * tx + m[4] * ty + m[8]  * tz;
	m[13] += m[1] * tx + m[5] * ty + m[9]  * tz;
	m[14] += m[2] * tx + m[6] * ty + m[10] * tz;
	m[15] += m[3] * tx + m[7] * ty + m[11] * tz;
	return m;
}

static float *_mat4Scale(float *m, const float *s)
{
	float sx = s[0], sy = s[1], sz = s[2];

	m[0]  *= sx; m[1]  *= sx; m[2]  *= sx;
	m[4]  *= sy; m[5]  *= sy; m[6]  *= sy;
	m[8]  *= sz; m[9]  *= sz; m[10] *= sz;
	return m;
}

static float *_mat4Perspective(float *m, float fovRad, float aspect, float zNear, float zFar)
{
	float p[16];
	float halfFov = fovRad * 0.5f;
	float f = cosf(halfFov) / sinf(halfFov);
	float invDiff = 1.0f / (zNear - zFar);

	memset(p, 0, sizeof(p));
	p[0]  = f / aspect;
	p[5]  = f;
	p[10] = (zNear + zFar) * invDiff;
	p[11] = -1.0f;
	p[14] = (2.0f * zNear * zFar) * invDiff;
	return _mat4Mul(m, m, p);
}

static float *_mat4Ortho(float *m, float l, float r, float b, float t, float n, float f)
{
	float o[16];
	float invRL = 1.0f / (r - l);
	float invTB = 1.0f / (t - b);
	float invFN = 1.0f / (f - n);

	memset(o, 0, sizeof(o));
	o[0]  = 2.0f * invRL;
	o[5]  = 2.0f * invTB;
	o[10] = -2.0f * invFN;
	o[12] = -(r + l) * invRL;
	o[13] = -(t + b) * invTB;
	o[14] = -(f + n) * invFN;
	o[15] = 1.0f;
	return _mat4Mul(m, m, o);
}

static float *_mat4Frustum(float *m, float l, float r, float b, float t, float n, float f)
{
	float fr[16];
	float twoN = n + n;
	float invFN = f - n;

	memset(fr, 0, sizeof(fr));
	fr[0]  = twoN / (r - l);
	fr[5]  = twoN / (t - b);
	fr[8]  = (r + l) / (r - l);
	fr[9]  = (t + b) / (t - b);
	fr[10] = -(f + n) / invFN;
	fr[11] = -1.0f;
	fr[14] = (-2.0f * f * n) / invFN;
	return _mat4Mul(m, m, fr);
}

static float *_mat4LookAt(float *m, const float *eye, const float *center, const float *up)
{
	float f[3], s[3], u[3], negEye[3];
	float v[16];
	float len, inv;

	f[0] = eye[0] - center[0];
	f[1] = eye[1] - center[1];
	f[2] = eye[2] - center[2];
	len = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
	inv = (len != 0.0f) ? (1.0f / len) : 0.0f;
	if (inv != 0.0f) {
		f[0] *= inv; f[1] *= inv; f[2] *= inv;
	}

	s[0] = up[1] * f[2] - up[2] * f[1];
	s[1] = up[2] * f[0] - up[0] * f[2];
	s[2] = up[0] * f[1] - up[1] * f[0];

	u[0] = f[1] * s[2] - f[2] * s[1];
	u[1] = f[2] * s[0] - f[0] * s[2];
	u[2] = f[0] * s[1] - f[1] * s[0];

	len = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
	inv = (len != 0.0f) ? (1.0f / len) : 0.0f;
	if (inv != 0.0f) {
		s[0] *= inv; s[1] *= inv; s[2] *= inv;
	}

	len = sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
	inv = (len != 0.0f) ? (1.0f / len) : 0.0f;
	if (inv != 0.0f) {
		u[0] *= inv; u[1] *= inv; u[2] *= inv;
	}

	memset(v, 0, sizeof(v));
	v[0]  = s[0]; v[4] = s[1]; v[8]  = s[2];
	v[1]  = u[0]; v[5] = u[1]; v[9]  = u[2];
	v[2]  = f[0]; v[6] = f[1]; v[10] = f[2];
	v[15] = 1.0f;

	_mat4Mul(m, m, v);
	negEye[0] = -eye[0];
	negEye[1] = -eye[1];
	negEye[2] = -eye[2];
	return _mat4Translate(m, negEye);
}

static float *_vec4Scale(float *dst, const float *src, float s)
{
	dst[0] = src[0] * s;
	dst[1] = src[1] * s;
	dst[2] = src[2] * s;
	dst[3] = src[3] * s;
	return dst;
}

static float *_mat4TransformPoint(float *dst, const float *m, const float *v)
{
	float x = m[0] * v[0] + m[4] * v[1] + m[8]  * v[2] + m[12] * v[3];
	float y = m[1] * v[0] + m[5] * v[1] + m[9]  * v[2] + m[13] * v[3];
	float z = m[2] * v[0] + m[6] * v[1] + m[10] * v[2] + m[14] * v[3];
	float w = m[3] * v[0] + m[7] * v[1] + m[11] * v[2] + m[15] * v[3];

	dst[0] = x * w;
	dst[1] = y * w;
	dst[2] = z * w;
	dst[3] = 1.0f;
	return dst;
}

static float *_mat4PostMul(float *a, const float *b)
{
	return _mat4Mul(a, a, b);
}

static void _mat4Copy(float *dst, const float *src)
{
	memcpy(dst, src, sizeof(float) * 16);
}

static void _mat4Inverse(float *dst, const float *src)
{
	float m[16];
	float s0, s1, s2, s3, s4, s5;
	float c5, c4, c3, c2, c1, c0;
	float det, invDet;

	memcpy(m, src, sizeof(m));

	s0 = m[0] * m[5]  - m[4] * m[1];
	s1 = m[0] * m[9]  - m[8] * m[1];
	s2 = m[0] * m[13] - m[12] * m[1];
	s3 = m[4] * m[9]  - m[8] * m[5];
	s4 = m[4] * m[13] - m[12] * m[5];
	s5 = m[8] * m[13] - m[12] * m[9];

	c5 = m[10] * m[15] - m[14] * m[11];
	c4 = m[6]  * m[15] - m[14] * m[7];
	c3 = m[6]  * m[11] - m[10] * m[7];
	c2 = m[2]  * m[15] - m[14] * m[3];
	c1 = m[2]  * m[11] - m[10] * m[3];
	c0 = m[2]  * m[7]  - m[6]  * m[3];

	det = s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0;
	invDet = (det != 0.0f) ? (1.0f / det) : 0.0f;

	dst[0]  = ( m[5]  * c5 - m[9]  * c4 + m[13] * c3) * invDet;
	dst[1]  = (-m[1]  * c5 + m[9]  * c2 - m[13] * c1) * invDet;
	dst[2]  = ( m[1]  * c4 - m[5]  * c2 + m[13] * c0) * invDet;
	dst[3]  = (-m[1]  * c3 + m[5]  * c1 - m[9]  * c0) * invDet;

	dst[4]  = (-m[4]  * c5 + m[8]  * c4 - m[12] * c3) * invDet;
	dst[5]  = ( m[0]  * c5 - m[8]  * c2 + m[12] * c1) * invDet;
	dst[6]  = (-m[0]  * c4 + m[4]  * c2 - m[12] * c0) * invDet;
	dst[7]  = ( m[0]  * c3 - m[4]  * c1 + m[8]  * c0) * invDet;

	dst[8]  = ( m[7]  * s5 - m[11] * s4 + m[15] * s3) * invDet;
	dst[9]  = (-m[3]  * s5 + m[11] * s2 - m[15] * s1) * invDet;
	dst[10] = ( m[3]  * s4 - m[7]  * s2 + m[15] * s0) * invDet;
	dst[11] = (-m[3]  * s3 + m[7]  * s1 - m[11] * s0) * invDet;

	dst[12] = (-m[6]  * s5 + m[10] * s4 - m[14] * s3) * invDet;
	dst[13] = ( m[2]  * s5 - m[10] * s2 + m[14] * s1) * invDet;
	dst[14] = (-m[2]  * s4 + m[6]  * s2 - m[14] * s0) * invDet;
	dst[15] = ( m[2]  * s3 - m[6]  * s1 + m[10] * s0) * invDet;
}

static void _matStackInit(float *buf, int capacity)
{
	s_matStackBase = buf;
	s_matStackCapacity = capacity;
	s_matStackTop = 0;
}

static void _matStackPush(const float *m)
{
	if (s_matStackTop < s_matStackCapacity) {
		memcpy(&s_matStackBase[s_matStackTop * 16], m, sizeof(float) * 16);
		s_matStackTop++;
	}
}

static void _matStackPop(float *m)
{
	if (s_matStackTop > 0) {
		s_matStackTop--;
		memcpy(m, &s_matStackBase[s_matStackTop * 16], sizeof(float) * 16);
	}
}

/* ---- GXM Allocators & Callbacks ---- */

static void *_patcherHostAlloc(void *userData, SceUInt32 size)
{
	(void)userData;
	return malloc(size);
}

static void _patcherHostFree(void *userData, void *mem)
{
	(void)userData;
	free(mem);
}

static void _displayCallback(const void *callbackData)
{
	const DisplayCallbackData *cb = (const DisplayCallbackData *)callbackData;
	DbgFontFbInfo dbgFb;
	SceDisplayFrameBuf fb;

	dbgFb.base        = cb->addr;
	dbgFb.pitch       = DISPLAY_STRIDE;
	dbgFb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	dbgFb.width       = DISPLAY_WIDTH;
	dbgFb.height      = DISPLAY_HEIGHT;
	sceDbgFontFlush(&dbgFb);

	memset(&fb, 0, sizeof(fb));
	fb.size        = sizeof(fb);
	fb.base        = cb->addr;
	fb.pitch       = DISPLAY_STRIDE;
	fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	fb.width       = DISPLAY_WIDTH;
	fb.height      = DISPLAY_HEIGHT;
	sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
	sceDisplayWaitVblankStart();
}

static const SceGxmProgramParameter *_findUniform(SceGxmShaderPatcherId progId, const char *name)
{
	const SceGxmProgram *prog = sceGxmShaderPatcherGetProgramFromId(progId);
	const SceGxmProgramParameter *param = sceGxmProgramFindParameterByName(prog, name);

	if (param != SCE_NULL &&
	    sceGxmProgramParameterGetCategory(param) == SCE_GXM_PARAMETER_CATEGORY_UNIFORM)
		return param;
	return SCE_NULL;
}

static SceUInt16 _findAttributeReg(SceGxmShaderPatcherId progId, const char *name)
{
	const SceGxmProgram *prog = sceGxmShaderPatcherGetProgramFromId(progId);
	const SceGxmProgramParameter *param = sceGxmProgramFindParameterByName(prog, name);

	if (param != SCE_NULL &&
	    sceGxmProgramParameterGetCategory(param) == SCE_GXM_PARAMETER_CATEGORY_ATTRIBUTE)
		return (SceUInt16)sceGxmProgramParameterGetResourceIndex(param);
	return (SceUInt16)0xFFFFu;
}

static void *_graphicsAlloc(SceKernelMemBlockType type, SceSize size, SceUInt32 alignment,
                            SceUInt32 attribs, SceUID *uid)
{
	void *mem = SCE_NULL;
	SceSize alignedSize;
	SceUID id;

	if (type == SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW) {
		if (alignment > 0x40000u)
			return SCE_NULL;
		alignedSize = (size + 0x3FFFFu) & ~0x3FFFFu;
	} else {
		if (alignment > 0x1000u)
			return SCE_NULL;
		alignedSize = (size + 0xFFFu) & ~0xFFFu;
	}

	id = sceKernelAllocMemBlock("oriduru", type, alignedSize, SCE_NULL);
	if (id < 0)
		return SCE_NULL;
	*uid = id;
	if (sceKernelGetMemBlockBase(id, &mem) != 0)
		return SCE_NULL;
	if (sceGxmMapMemory(mem, alignedSize, attribs) != 0)
		return SCE_NULL;
	return mem;
}

static void _graphicsFree(SceUID uid)
{
	void *mem = SCE_NULL;
	sceKernelGetMemBlockBase(uid, &mem);
	sceGxmUnmapMemory(mem);
	sceKernelFreeMemBlock(uid);
}

static void _updateCrane(int idx)
{
	OriduruCrane *c = &s_cranes[idx];
	float t;
	double tDbl;

	t = c->phase + c->speed;
	c->phase = t;

	c->posZ = cosf(t) * 6.0f - 13.0f;
	c->posX = sinf(t + t) * 10.0f;
	c->posY = sinf(t / 3.4f) * 6.0f;

	{
		float yaw = (float)((sinf(t) * 2.677945331731115 - (M_PI * 0.5)) * 180.0 / M_PI);
		if (c->speed < 0.0f)
			yaw += 180.0f;
		c->yawDeg = yaw;
	}

	tDbl = (double)c->phase;
	if (tDbl > 106.81415022205297) {
		tDbl -= 106.81415022205297;
		c->phase = (float)tDbl;
	}
	if (tDbl < -106.81415022205297) {
		tDbl += 106.81415022205297;
		c->phase = (float)tDbl;
	}
}

/* ---- Main GXM Oriduru Stress Thread ---- */

static int _gxmTestThread(SceSize args, void *argp)
{
	SceGxmInitializeParams initParams;
	SceGxmContextParams ctxParams;
	SceGxmRenderTargetParams rtParams;
	SceGxmShaderPatcherParams patcherParams;
	SceGxmVertexAttribute attrs[2];
	SceGxmVertexStream stream;
	void *vdmRing, *vertexRing, *fragmentRing, *fragmentUsseRing;
	void *patcherBuf, *patcherUsse;
	SceUInt32 fragUsseOff = 0, patchVertUsseOff = 0, patchFragUsseOff = 0;
	SceUInt32 rtDriverSize = 0;
	void *uniformBuf = SCE_NULL;
	int i, ret;

	(void)args;
	(void)argp;

	for (i = 0; i < 128 * 128; ++i)
		s_overdrawTexSrc[i] = 0xFFFFFFFFu;

	memset(&initParams, 0, sizeof(initParams));
	initParams.flags                        = 0;
	initParams.displayQueueMaxPendingCount  = 2;
	initParams.displayQueueCallback         = _displayCallback;
	initParams.displayQueueCallbackDataSize = sizeof(DisplayCallbackData);
	initParams.parameterBufferSize          = SCE_GXM_DEFAULT_PARAMETER_BUFFER_SIZE;
	sceGxmInitialize(&initParams);

	s_contextHostMem = malloc(0x800u);
	vdmRing      = _graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x20000u,  4, SCE_GXM_MEMORY_ATTRIB_READ, &s_vdmRingUid);
	vertexRing   = _graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x200000u, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_vertexRingUid);
	fragmentRing = _graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x80000u,  4, SCE_GXM_MEMORY_ATTRIB_READ, &s_fragmentRingUid);

	fragmentUsseRing = SCE_NULL;
	{
		void *base = SCE_NULL;
		SceUID uid = sceKernelAllocMemBlock("oriduru", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x4000u, SCE_NULL);
		if (uid >= 0) {
			s_fragmentUsseRingUid = uid;
			if (sceKernelGetMemBlockBase(uid, &base) == 0 &&
			    sceGxmMapFragmentUsseMemory(base, 0x4000u, &fragUsseOff) == 0) {
				fragmentUsseRing = base;
			}
		}
	}

	memset(&ctxParams, 0, sizeof(ctxParams));
	ctxParams.hostMem                       = s_contextHostMem;
	ctxParams.hostMemSize                   = 0x800u;
	ctxParams.vdmRingBufferMem              = vdmRing;
	ctxParams.vdmRingBufferMemSize          = 0x20000u;
	ctxParams.vertexRingBufferMem           = vertexRing;
	ctxParams.vertexRingBufferMemSize       = 0x200000u;
	ctxParams.fragmentRingBufferMem         = fragmentRing;
	ctxParams.fragmentRingBufferMemSize     = 0x80000u;
	ctxParams.fragmentUsseRingBufferMem     = fragmentUsseRing;
	ctxParams.fragmentUsseRingBufferMemSize = 0x4000u;
	ctxParams.fragmentUsseRingBufferOffset  = fragUsseOff;
	s_gxmContext = SCE_NULL;
	sceGxmCreateContext(&ctxParams, &s_gxmContext);

	memset(&rtParams, 0, sizeof(rtParams));
	rtParams.flags                = 0;
	rtParams.width                = DISPLAY_WIDTH;
	rtParams.height               = DISPLAY_HEIGHT;
	rtParams.scenesPerFrame       = 1;
	rtParams.multisampleMode      = SCE_GXM_MULTISAMPLE_NONE;
	rtParams.multisampleLocations = 0;
	rtParams.driverMemBlock       = -1;
	sceGxmGetRenderTargetMemSize(&rtParams, &rtDriverSize);
	s_rtMemBlock = sceKernelAllocMemBlock("SampleRT", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, rtDriverSize, SCE_NULL);
	rtParams.driverMemBlock = s_rtMemBlock;
	s_renderTarget = SCE_NULL;
	sceGxmCreateRenderTarget(&rtParams, &s_renderTarget);

	for (i = 0; i < DISPLAY_BUFFER_COUNT; ++i) {
		s_displayBufData[i] = _graphicsAlloc(
			SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
			3145728u, 4,
			SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE,
			&s_displayBufUid[i]);
		sceGxmColorSurfaceInit(
			&s_displaySurface[i],
			SCE_GXM_COLOR_FORMAT_U8U8U8U8_ABGR,
			SCE_GXM_COLOR_SURFACE_LINEAR,
			SCE_GXM_COLOR_SURFACE_SCALE_NONE,
			SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT,
			DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_STRIDE,
			s_displayBufData[i]);
		sceGxmSyncObjectCreate(&s_displaySync[i]);
	}
	s_frontBufferIdx = 0;
	s_backBufferIdx  = 0;

	s_depthBufData = _graphicsAlloc(
		SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
		2088960u, 16,
		SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE,
		&s_depthBufUid);
	sceGxmDepthStencilSurfaceInit(
		&s_depthSurface,
		SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24,
		SCE_GXM_DEPTH_STENCIL_SURFACE_TILED,
		DISPLAY_WIDTH,
		s_depthBufData,
		SCE_NULL);

	patcherBuf = _graphicsAlloc(
		SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
		0x10000u, 4,
		SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE,
		&s_patcherBufUid);

	patcherUsse = SCE_NULL;
	{
		void *base = SCE_NULL;
		SceUID uid = sceKernelAllocMemBlock("oriduru", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 0x10000u, SCE_NULL);
		if (uid >= 0) {
			s_patcherUsseUid = uid;
			if (sceKernelGetMemBlockBase(uid, &base) == 0 &&
			    sceGxmMapVertexUsseMemory(base, 0x10000u, &patchVertUsseOff) == 0 &&
			    sceGxmMapFragmentUsseMemory(base, 0x10000u, &patchFragUsseOff) == 0) {
				patcherUsse = base;
			}
		}
	}

	memset(&patcherParams, 0, sizeof(patcherParams));
	patcherParams.hostAllocCallback    = _patcherHostAlloc;
	patcherParams.hostFreeCallback     = _patcherHostFree;
	patcherParams.bufferMem            = patcherBuf;
	patcherParams.bufferMemSize        = 0x10000u;
	patcherParams.vertexUsseMem        = patcherUsse;
	patcherParams.vertexUsseMemSize    = 0x10000u;
	patcherParams.vertexUsseOffset     = patchVertUsseOff;
	patcherParams.fragmentUsseMem      = patcherUsse;
	patcherParams.fragmentUsseMemSize  = 0x10000u;
	patcherParams.fragmentUsseOffset   = patchFragUsseOff;
	s_shaderPatcher = SCE_NULL;
	sceGxmShaderPatcherCreate(&patcherParams, &s_shaderPatcher);

	/* Register all 8 GXP shaders */
	sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_clear_v_gxp_start,   &s_clearVertId);
	sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_clear_f_gxp_start,   &s_clearFragId);
	sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_basic_v_gxp_start,   &s_basicVertId);
	sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_basic_f_gxp_start,   &s_basicFragId);
	sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_oriduru_v_gxp_start, &s_oriduruVertId);
	sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_oriduru_f_gxp_start, &s_oriduruFragId);
	sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_quad2d_v_gxp_start,  &s_quad2dVertId);
	sceGxmShaderPatcherRegisterProgram(s_shaderPatcher, &_binary_quad2d_f_gxp_start,  &s_quad2dFragId);

	/* Look up all uniforms */
	s_vParamW    = _findUniform(s_oriduruVertId, "w");
	s_vParamV    = _findUniform(s_oriduruVertId, "v");
	s_vParamP    = _findUniform(s_oriduruVertId, "p");
	s_vParamLpos = _findUniform(s_oriduruVertId, "lpos");
	s_vParamEpos = _findUniform(s_oriduruVertId, "epos");
	s_vParamAc   = _findUniform(s_oriduruVertId, "ac");
	s_vParamLac  = _findUniform(s_oriduruVertId, "lac");
	s_vParamLdc  = _findUniform(s_oriduruVertId, "ldc");
	s_vParamLsc  = _findUniform(s_oriduruVertId, "lsc");
	s_vParamLka  = _findUniform(s_oriduruVertId, "lka");
	s_vParamLkb  = _findUniform(s_oriduruVertId, "lkb");
	s_vParamLkc  = _findUniform(s_oriduruVertId, "lkc");
	s_vParamMec  = _findUniform(s_oriduruVertId, "mec");
	s_vParamMac  = _findUniform(s_oriduruVertId, "mac");
	s_vParamMdc  = _findUniform(s_oriduruVertId, "mdc");
	s_vParamMsc  = _findUniform(s_oriduruVertId, "msc");
	s_vParamMk   = _findUniform(s_oriduruVertId, "mk");
	s_vParamFzs  = _findUniform(s_oriduruVertId, "fzs");
	s_vParamFze  = _findUniform(s_oriduruVertId, "fze");

	s_fParamLpos = _findUniform(s_oriduruFragId, "lpos");
	s_fParamEpos = _findUniform(s_oriduruFragId, "epos");
	s_fParamAc   = _findUniform(s_oriduruFragId, "ac");
	s_fParamLac  = _findUniform(s_oriduruFragId, "lac");
	s_fParamLdc  = _findUniform(s_oriduruFragId, "ldc");
	s_fParamLsc  = _findUniform(s_oriduruFragId, "lsc");
	s_fParamLka  = _findUniform(s_oriduruFragId, "lka");
	s_fParamLkb  = _findUniform(s_oriduruFragId, "lkb");
	s_fParamLkc  = _findUniform(s_oriduruFragId, "lkc");
	s_fParamMec  = _findUniform(s_oriduruFragId, "mec");
	s_fParamMac  = _findUniform(s_oriduruFragId, "mac");
	s_fParamMdc  = _findUniform(s_oriduruFragId, "mdc");
	s_fParamMsc  = _findUniform(s_oriduruFragId, "msc");
	s_fParamMk   = _findUniform(s_oriduruFragId, "mk");
	s_fParamFc   = _findUniform(s_oriduruFragId, "fc");
	s_fParamFge  = _findUniform(s_oriduruFragId, "fge");
	s_qParamTex  = _findUniform(s_quad2dVertId,  "tex");

	/* 1. Clear pass setup */
	attrs[0].streamIndex    = 0;
	attrs[0].offset         = 0;
	attrs[0].format         = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attrs[0].componentCount = 3;
	attrs[0].regIndex       = _findAttributeReg(s_clearVertId, "aPosition");
	stream.stride           = sizeof(ClearVertex);
	stream.indexSource      = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
	sceGxmShaderPatcherCreateVertexProgram(s_shaderPatcher, s_clearVertId, attrs, 1, &stream, 1, &s_clearVertProg);
	sceGxmShaderPatcherCreateFragmentProgram(
		s_shaderPatcher, s_clearFragId,
		SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4, SCE_GXM_MULTISAMPLE_NONE, SCE_NULL,
		sceGxmShaderPatcherGetProgramFromId(s_clearVertId), &s_clearFragProg);

	s_clearVertData = (ClearVertex *)_graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 36, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_clearVertUid);
	s_clearIdxData  = (SceUInt16 *)_graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 6, 2, SCE_GXM_MEMORY_ATTRIB_READ, &s_clearIdxUid);
	s_clearVertData[0].x = -1.0f; s_clearVertData[0].y = -1.0f; s_clearVertData[0].z = 1.0f;
	s_clearVertData[1].x =  3.0f; s_clearVertData[1].y = -1.0f; s_clearVertData[1].z = 1.0f;
	s_clearVertData[2].x = -1.0f; s_clearVertData[2].y =  3.0f; s_clearVertData[2].z = 1.0f;
	s_clearIdxData[0] = 0; s_clearIdxData[1] = 1; s_clearIdxData[2] = 2;

	/* 2. Background gradient quad setup */
	attrs[0].streamIndex    = 0;
	attrs[0].offset         = 0;
	attrs[0].format         = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attrs[0].componentCount = 3;
	attrs[0].regIndex       = _findAttributeReg(s_basicVertId, "aPosition");
	attrs[1].streamIndex    = 0;
	attrs[1].offset         = 12;
	attrs[1].format         = SCE_GXM_ATTRIBUTE_FORMAT_U8N;
	attrs[1].componentCount = 4;
	attrs[1].regIndex       = _findAttributeReg(s_basicVertId, "aColor");
	stream.stride           = sizeof(BasicVertex);
	stream.indexSource      = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
	sceGxmShaderPatcherCreateVertexProgram(s_shaderPatcher, s_basicVertId, attrs, 2, &stream, 1, &s_basicVertProg);
	sceGxmShaderPatcherCreateFragmentProgram(
		s_shaderPatcher, s_basicFragId,
		SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4, SCE_GXM_MULTISAMPLE_NONE, SCE_NULL,
		sceGxmShaderPatcherGetProgramFromId(s_basicVertId), &s_basicFragProg);

	s_basicVertData = (BasicVertex *)_graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 64, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_basicVertUid);
	s_basicIdxData  = (SceUInt16 *)_graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 8, 2, SCE_GXM_MEMORY_ATTRIB_READ, &s_basicIdxUid);
	s_basicVertData[0].x = -1.0f; s_basicVertData[0].y = -0.5f; s_basicVertData[0].z = 1.0f; s_basicVertData[0].color = 0xFFFFFFFFu;
	s_basicVertData[1].x =  1.0f; s_basicVertData[1].y = -0.5f; s_basicVertData[1].z = 1.0f; s_basicVertData[1].color = 0xFFFFFFFFu;
	s_basicVertData[2].x = -1.0f; s_basicVertData[2].y =  2.0f; s_basicVertData[2].z = 1.0f; s_basicVertData[2].color = 0xFF0000FFu;
	s_basicVertData[3].x =  1.0f; s_basicVertData[3].y =  2.0f; s_basicVertData[3].z = 1.0f; s_basicVertData[3].color = 0xFF0000FFu;
	s_basicIdxData[0] = 0; s_basicIdxData[1] = 1; s_basicIdxData[2] = 2; s_basicIdxData[3] = 3;

	/* 3. Oriduru crane lit mesh setup */
	attrs[0].streamIndex    = 0;
	attrs[0].offset         = 0;
	attrs[0].format         = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attrs[0].componentCount = 3;
	attrs[0].regIndex       = _findAttributeReg(s_oriduruVertId, "aPosition");
	attrs[1].streamIndex    = 0;
	attrs[1].offset         = 12;
	attrs[1].format         = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attrs[1].componentCount = 3;
	attrs[1].regIndex       = _findAttributeReg(s_oriduruVertId, "aNormal");
	stream.stride           = sizeof(OriduruVertex);
	stream.indexSource      = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
	sceGxmShaderPatcherCreateVertexProgram(s_shaderPatcher, s_oriduruVertId, attrs, 2, &stream, 1, &s_oriduruVertProg);
	sceGxmShaderPatcherCreateFragmentProgram(
		s_shaderPatcher, s_oriduruFragId,
		SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4, SCE_GXM_MULTISAMPLE_NONE, SCE_NULL,
		sceGxmShaderPatcherGetProgramFromId(s_oriduruVertId), &s_oriduruFragProg);

	for (i = 0; i < ORIDURU_PART_COUNT; ++i) {
		SceSize vbSize = s_oriduruParts[i].vertexCount * sizeof(OriduruVertex);
		SceSize ibSize = s_oriduruParts[i].indexCount * sizeof(SceUInt16);
		s_partVertData[i] = _graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, vbSize, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_partVertUid[i]);
		s_partIdxData[i]  = _graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, ibSize, 2, SCE_GXM_MEMORY_ATTRIB_READ, &s_partIdxUid[i]);
		memcpy(s_partVertData[i], s_oriduruParts[i].vertices, vbSize);
		memcpy(s_partIdxData[i],  s_oriduruParts[i].indices,  ibSize);
	}

	/* 4. 2D textured overdraw quad setup */
	attrs[0].streamIndex    = 0;
	attrs[0].offset         = 0;
	attrs[0].format         = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attrs[0].componentCount = 3;
	attrs[0].regIndex       = _findAttributeReg(s_quad2dVertId, "aPosition");
	attrs[1].streamIndex    = 0;
	attrs[1].offset         = 12;
	attrs[1].format         = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attrs[1].componentCount = 2;
	attrs[1].regIndex       = _findAttributeReg(s_quad2dVertId, "aTexCoord");
	stream.stride           = sizeof(Quad2DVertex);
	stream.indexSource      = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;
	sceGxmShaderPatcherCreateVertexProgram(s_shaderPatcher, s_quad2dVertId, attrs, 2, &stream, 1, &s_quad2dVertProg);
	sceGxmShaderPatcherCreateFragmentProgram(
		s_shaderPatcher, s_quad2dFragId,
		SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4, SCE_GXM_MULTISAMPLE_NONE, SCE_NULL,
		sceGxmShaderPatcherGetProgramFromId(s_quad2dVertId), &s_quad2dFragProg);

	s_quad2dVertData = (Quad2DVertex *)_graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 80, 4, SCE_GXM_MEMORY_ATTRIB_READ, &s_quad2dVertUid);
	s_quad2dIdxData  = (SceUInt16 *)_graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 8, 2, SCE_GXM_MEMORY_ATTRIB_READ, &s_quad2dIdxUid);
	s_quad2dVertData[0].x =   0.0f; s_quad2dVertData[0].y =   0.0f; s_quad2dVertData[0].z = -1.0f; s_quad2dVertData[0].u =   0.0f; s_quad2dVertData[0].v =   0.0f;
	s_quad2dVertData[1].x =   0.0f; s_quad2dVertData[1].y = 544.0f; s_quad2dVertData[1].z = -1.0f; s_quad2dVertData[1].u =   0.0f; s_quad2dVertData[1].v = 128.0f;
	s_quad2dVertData[2].x = 960.0f; s_quad2dVertData[2].y =   0.0f; s_quad2dVertData[2].z = -1.0f; s_quad2dVertData[2].u = 128.0f; s_quad2dVertData[2].v =   0.0f;
	s_quad2dVertData[3].x = 960.0f; s_quad2dVertData[3].y = 544.0f; s_quad2dVertData[3].z = -1.0f; s_quad2dVertData[3].u = 128.0f; s_quad2dVertData[3].v = 128.0f;
	s_quad2dIdxData[0] = 0; s_quad2dIdxData[1] = 1; s_quad2dIdxData[2] = 2; s_quad2dIdxData[3] = 3;

	s_quad2dTexData = _graphicsAlloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 0x10000u, 16, SCE_GXM_MEMORY_ATTRIB_READ, &s_quad2dTexUid);
	sceGxmTextureInitLinear(&s_quad2dTexture, s_quad2dTexData, SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR, 128, 128, 1);
	sceGxmTextureSetMinFilter(&s_quad2dTexture, SCE_GXM_TEXTURE_FILTER_LINEAR);
	sceGxmTextureSetMagFilter(&s_quad2dTexture, SCE_GXM_TEXTURE_FILTER_LINEAR);
	sceGxmTextureSetMipFilter(&s_quad2dTexture, SCE_GXM_TEXTURE_MIP_FILTER_ENABLED);
	sceGxmTextureSetUAddrMode(&s_quad2dTexture, SCE_GXM_TEXTURE_ADDR_REPEAT);
	sceGxmTextureSetVAddrMode(&s_quad2dTexture, SCE_GXM_TEXTURE_ADDR_REPEAT);
	memcpy(s_quad2dTexData, s_overdrawTexSrc, 0x10000u);
	s_quad2dTexSize[0] = 128.0f;
	s_quad2dTexSize[1] = 128.0f;

	/* Initialize camera, lighting, fog, and 1,000 cranes */
	_mat4Identity(s_projMat);
	_mat4Perspective(s_projMat, 0.785398185f, 960.0f / 544.0f, 1.0f, 100.0f);
	_mat4Identity(s_viewMat);
	_matStackInit(s_matStackStorage, MATRIX_STACK_MAX);

	s_lightPos[0] = 0.0f; s_lightPos[1] = 1.0f; s_lightPos[2] = -1.0f; s_lightPos[3] = 1.0f;
	s_eyePos[0]   = 0.0f; s_eyePos[1]   = 0.0f; s_eyePos[2]   =  1.0f; s_eyePos[3]   = 1.0f;

	s_ambientColor[0] = 0.5f; s_ambientColor[1] = 0.5f; s_ambientColor[2] = 0.5f;
	s_lightAmbient[0] = 0.1f; s_lightAmbient[1] = 0.1f; s_lightAmbient[2] = 0.1f;
	s_lightDiffuse[0] = 0.8f; s_lightDiffuse[1] = 0.8f; s_lightDiffuse[2] = 0.8f;
	s_lightSpecular[0] = 0.8f; s_lightSpecular[1] = 0.8f; s_lightSpecular[2] = 0.8f;
	s_lightAttenA = 1.0f;
	s_lightAttenB = 0.0f;
	s_lightAttenC = 0.0f;

	s_matEmissive[0] = 0.0f; s_matEmissive[1] = 0.0f; s_matEmissive[2] = 0.0f;
	s_matAmbient[0]  = 0.5f; s_matAmbient[1]  = 0.5f; s_matAmbient[2]  = 0.5f;
	s_matDiffuse[0]  = 1.0f; s_matDiffuse[1]  = 1.0f; s_matDiffuse[2]  = 1.0f;
	s_matSpecular[0] = 1.0f; s_matSpecular[1] = 1.0f; s_matSpecular[2] = 1.0f;
	s_matShininess   = 100.0f;
	s_fogStart       = 15.0f;
	s_fogEnd         = 40.0f;
	s_fogEnable      = 1.0f;
	s_fogColor[0]    = 1.0f; s_fogColor[1] = 0.5f; s_fogColor[2] = 0.5f;
	s_sceneOffset[0] = 0.0f; s_sceneOffset[1] = 0.0f; s_sceneOffset[2] = -10.0f;

	memset(s_cranes, 0, sizeof(s_cranes));
	for (i = 0; i < MAX_CRANES; ++i) {
		int slot = 0;
		while (slot < MAX_CRANES && s_cranes[slot].speed != 0.0f)
			slot++;
		if (slot >= MAX_CRANES)
			continue;

		switch (rand() % 6) {
		case 0: s_cranes[slot].color = 0xFFFFFFFFu; break;
		case 1: s_cranes[slot].color = 0xFF8080FFu; break;
		case 2: s_cranes[slot].color = 0xFF80FFFFu; break;
		case 3: s_cranes[slot].color = 0xFF80FF80u; break;
		case 4: s_cranes[slot].color = 0xFFFF80FFu; break;
		case 5: s_cranes[slot].color = 0xFFFF8080u; break;
		default: break;
		}
		s_cranes[slot].speed = (float)(rand() % 20) * 0.001f + 0.02f;
		if ((rand() & 1) != 0)
			s_cranes[slot].speed = -s_cranes[slot].speed;
		s_cranes[slot].phase = (float)(rand() % 257) * 0.1111f;
		_updateCrane(slot);
	}

	{
		SceUInt32 dbgFontOpt = 1;
		ret = sceDbgFontInit(&dbgFontOpt);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: sceDbgFontInit(), ret=0x%08x\n", "test_gxm.c", 1242, ret);
	}

	pdDbgPrint("%s:%d: debug: ## %s: INIT SUCCEEDED ##\n", "test_gxm.c", 1338, "oriduru");

	for (;;) {
		SceUInt8 running;
		int vnzVipCnt = 0;
		char overlayBuf[32];

		sceKernelLockMutex(s_gxmMutex, 1, SCE_NULL);
		running = s_gxmRunning;
		sceKernelUnlockMutex(s_gxmMutex, 1);

		snprintf(overlayBuf, sizeof(overlayBuf), "ArmMaxLP Cnt = %d", pdTestPowerGetArmCoreLoadLowCount());
		sceDbgFontPrint(20, 40, 0xFF00FF00u, overlayBuf);
		pdLibVnzVipGetCount(1, &vnzVipCnt);
		snprintf(overlayBuf, sizeof(overlayBuf), "VIPVNZ   Cnt = %d", vnzVipCnt);
		sceDbgFontPrint(20, 60, 0xFF00FF00u, overlayBuf);

		if (!running)
			break;

		for (i = 0; i < MAX_CRANES; ++i) {
			if (s_cranes[i].speed == 0.0f)
				break;
			_updateCrane(i);
		}

		sceGxmBeginScene(
			s_gxmContext, 0, s_renderTarget, SCE_NULL, SCE_NULL,
			s_displaySync[s_backBufferIdx],
			&s_displaySurface[s_backBufferIdx],
			&s_depthSurface);

		/* Pass 1: Clear */
		sceGxmSetVertexProgram(s_gxmContext, s_clearVertProg);
		sceGxmSetFragmentProgram(s_gxmContext, s_clearFragProg);
		sceGxmSetVertexStream(s_gxmContext, 0, s_clearVertData);
		sceGxmDraw(s_gxmContext, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, s_clearIdxData, 3);

		/* Pass 2: Background gradient */
		sceGxmSetVertexProgram(s_gxmContext, s_basicVertProg);
		sceGxmSetFragmentProgram(s_gxmContext, s_basicFragProg);
		sceGxmSetVertexStream(s_gxmContext, 0, s_basicVertData);
		sceGxmDraw(s_gxmContext, SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, SCE_GXM_INDEX_FORMAT_U16, s_basicIdxData, 4);

		/* Pass 3: 1,000 Origami Cranes */
		sceGxmSetVertexProgram(s_gxmContext, s_oriduruVertProg);
		sceGxmSetFragmentProgram(s_gxmContext, s_oriduruFragProg);
		_mat4Identity(s_worldMat);
		_mat4Translate(s_worldMat, s_sceneOffset);

		for (i = 0; i < MAX_CRANES; ++i) {
			float invWorld[16];
			float localLight[4], localEye[4];
			float pos[3], scaleVec[3];
			float r, g, b;
			int p;

			if (s_cranes[i].speed == 0.0f)
				break;

			_matStackPush(s_worldMat);
			pos[0] = s_cranes[i].posX;
			pos[1] = s_cranes[i].posY;
			pos[2] = s_cranes[i].posZ;
			_mat4Translate(s_worldMat, pos);
			_mat4RotateY(s_worldMat, s_cranes[i].yawDeg * (float)(M_PI / 180.0));
			scaleVec[0] = 0.25f;
			scaleVec[1] = 0.25f;
			scaleVec[2] = 0.25f;
			_mat4Scale(s_worldMat, scaleVec);

			_mat4Inverse(invWorld, s_worldMat);
			_mat4TransformPoint(localLight, invWorld, s_lightPos);
			_mat4TransformPoint(localEye,   invWorld, s_eyePos);

			r = (float)((s_cranes[i].color >> 16) & 0xFFu) / 255.0f;
			g = (float)((s_cranes[i].color >>  8) & 0xFFu) / 255.0f;
			b = (float)((s_cranes[i].color      ) & 0xFFu) / 255.0f;
			s_matAmbient[0]  = r; s_matAmbient[1]  = g; s_matAmbient[2]  = b;
			s_matDiffuse[0]  = r; s_matDiffuse[1]  = g; s_matDiffuse[2]  = b;
			s_matSpecular[0] = r; s_matSpecular[1] = g; s_matSpecular[2] = b;
			s_fogEnable      = 1.0f;

			sceGxmReserveVertexDefaultUniformBuffer(s_gxmContext, &uniformBuf);
			sceGxmSetUniformDataF(uniformBuf, s_vParamW,    0, 16, s_worldMat);
			sceGxmSetUniformDataF(uniformBuf, s_vParamV,    0, 16, s_viewMat);
			sceGxmSetUniformDataF(uniformBuf, s_vParamP,    0, 16, s_projMat);
			sceGxmSetUniformDataF(uniformBuf, s_vParamLpos, 0,  3, localLight);
			sceGxmSetUniformDataF(uniformBuf, s_vParamEpos, 0,  3, localEye);
			sceGxmSetUniformDataF(uniformBuf, s_vParamAc,   0,  3, s_ambientColor);
			sceGxmSetUniformDataF(uniformBuf, s_vParamLac,  0,  3, s_lightAmbient);
			sceGxmSetUniformDataF(uniformBuf, s_vParamLdc,  0,  3, s_lightDiffuse);
			sceGxmSetUniformDataF(uniformBuf, s_vParamLsc,  0,  3, s_lightSpecular);
			sceGxmSetUniformDataF(uniformBuf, s_vParamLka,  0,  1, &s_lightAttenA);
			sceGxmSetUniformDataF(uniformBuf, s_vParamLkb,  0,  1, &s_lightAttenB);
			sceGxmSetUniformDataF(uniformBuf, s_vParamLkc,  0,  1, &s_lightAttenC);
			sceGxmSetUniformDataF(uniformBuf, s_vParamMec,  0,  3, s_matEmissive);
			sceGxmSetUniformDataF(uniformBuf, s_vParamMac,  0,  3, s_matAmbient);
			sceGxmSetUniformDataF(uniformBuf, s_vParamMdc,  0,  3, s_matDiffuse);
			sceGxmSetUniformDataF(uniformBuf, s_vParamMsc,  0,  3, s_matSpecular);
			sceGxmSetUniformDataF(uniformBuf, s_vParamMk,   0,  1, &s_matShininess);
			sceGxmSetUniformDataF(uniformBuf, s_vParamFzs,  0,  1, &s_fogStart);
			sceGxmSetUniformDataF(uniformBuf, s_vParamFze,  0,  1, &s_fogEnd);

			sceGxmReserveFragmentDefaultUniformBuffer(s_gxmContext, &uniformBuf);
			sceGxmSetUniformDataF(uniformBuf, s_fParamLpos, 0, 3, localLight);
			sceGxmSetUniformDataF(uniformBuf, s_fParamEpos, 0, 3, localEye);
			sceGxmSetUniformDataF(uniformBuf, s_fParamAc,   0, 3, s_ambientColor);
			sceGxmSetUniformDataF(uniformBuf, s_fParamLac,  0, 3, s_lightAmbient);
			sceGxmSetUniformDataF(uniformBuf, s_fParamLdc,  0, 3, s_lightDiffuse);
			sceGxmSetUniformDataF(uniformBuf, s_fParamLsc,  0, 3, s_lightSpecular);
			sceGxmSetUniformDataF(uniformBuf, s_fParamLka,  0, 1, &s_lightAttenA);
			sceGxmSetUniformDataF(uniformBuf, s_fParamLkb,  0, 1, &s_lightAttenB);
			sceGxmSetUniformDataF(uniformBuf, s_fParamLkc,  0, 1, &s_lightAttenC);
			sceGxmSetUniformDataF(uniformBuf, s_fParamMec,  0, 3, s_matEmissive);
			sceGxmSetUniformDataF(uniformBuf, s_fParamMac,  0, 3, s_matAmbient);
			sceGxmSetUniformDataF(uniformBuf, s_fParamMdc,  0, 3, s_matDiffuse);
			sceGxmSetUniformDataF(uniformBuf, s_fParamMsc,  0, 3, s_matSpecular);
			sceGxmSetUniformDataF(uniformBuf, s_fParamMk,   0, 1, &s_matShininess);
			sceGxmSetUniformDataF(uniformBuf, s_fParamFc,   0, 3, s_fogColor);
			sceGxmSetUniformDataF(uniformBuf, s_fParamFge,  0, 1, &s_fogEnable);

			for (p = 0; p < ORIDURU_PART_COUNT; ++p) {
				sceGxmSetVertexStream(s_gxmContext, 0, s_partVertData[p]);
				sceGxmDraw(
					s_gxmContext,
					s_oriduruParts[p].primitiveType,
					SCE_GXM_INDEX_FORMAT_U16,
					s_partIdxData[p],
					s_oriduruParts[p].indexCount);
			}
			_matStackPop(s_worldMat);
		}

		/* Pass 4: 1,500 full-screen textured overdraw quads for GPU fill-rate load */
		sceGxmSetVertexProgram(s_gxmContext, s_quad2dVertProg);
		sceGxmSetFragmentProgram(s_gxmContext, s_quad2dFragProg);
		sceGxmSetFragmentTexture(s_gxmContext, 0, &s_quad2dTexture);
		sceGxmReserveVertexDefaultUniformBuffer(s_gxmContext, &uniformBuf);
		sceGxmSetUniformDataF(uniformBuf, s_qParamTex, 0, 2, s_quad2dTexSize);
		sceGxmSetVertexStream(s_gxmContext, 0, s_quad2dVertData);
		for (i = 0; i < OVERDRAW_QUAD_COUNT; ++i) {
			sceGxmDraw(s_gxmContext, SCE_GXM_PRIMITIVE_TRIANGLE_STRIP,
			           SCE_GXM_INDEX_FORMAT_U16, s_quad2dIdxData, 4);
		}

		sceGxmEndScene(s_gxmContext, SCE_NULL, SCE_NULL);
		sceGxmPadHeartbeat(&s_displaySurface[s_backBufferIdx], s_displaySync[s_backBufferIdx]);

		{
			DisplayCallbackData cb;
			cb.addr = s_displayBufData[s_backBufferIdx];
			sceGxmDisplayQueueAddEntry(s_displaySync[s_frontBufferIdx], s_displaySync[s_backBufferIdx], &cb);
		}
		s_frontBufferIdx = s_backBufferIdx;
		s_backBufferIdx  = (s_backBufferIdx + 1u) % DISPLAY_BUFFER_COUNT;
	}

	/* Cleanup */
	sceGxmFinish(s_gxmContext);
	sceGxmDisplayQueueFinish();
	sceDbgFontTerm();

	_graphicsFree(s_quad2dTexUid);
	_graphicsFree(s_quad2dIdxUid);
	_graphicsFree(s_quad2dVertUid);
	for (i = 0; i < ORIDURU_PART_COUNT; ++i) {
		_graphicsFree(s_partIdxUid[i]);
		_graphicsFree(s_partVertUid[i]);
	}
	_graphicsFree(s_basicIdxUid);
	_graphicsFree(s_basicVertUid);
	_graphicsFree(s_clearIdxUid);
	_graphicsFree(s_clearVertUid);

	sceGxmShaderPatcherReleaseFragmentProgram(s_shaderPatcher, s_quad2dFragProg);
	sceGxmShaderPatcherReleaseVertexProgram(s_shaderPatcher, s_quad2dVertProg);
	sceGxmShaderPatcherReleaseFragmentProgram(s_shaderPatcher, s_oriduruFragProg);
	sceGxmShaderPatcherReleaseVertexProgram(s_shaderPatcher, s_oriduruVertProg);
	sceGxmShaderPatcherReleaseFragmentProgram(s_shaderPatcher, s_basicFragProg);
	sceGxmShaderPatcherReleaseVertexProgram(s_shaderPatcher, s_basicVertProg);
	sceGxmShaderPatcherReleaseFragmentProgram(s_shaderPatcher, s_clearFragProg);
	sceGxmShaderPatcherReleaseVertexProgram(s_shaderPatcher, s_clearVertProg);

	_graphicsFree(s_depthBufUid);
	for (i = 0; i < DISPLAY_BUFFER_COUNT; ++i) {
		sceGxmSyncObjectDestroy(s_displaySync[i]);
		_graphicsFree(s_displayBufUid[i]);
	}

	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_quad2dFragId);
	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_quad2dVertId);
	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_oriduruFragId);
	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_oriduruVertId);
	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_basicFragId);
	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_basicVertId);
	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_clearFragId);
	sceGxmShaderPatcherUnregisterProgram(s_shaderPatcher, s_clearVertId);
	sceGxmShaderPatcherDestroy(s_shaderPatcher);

	{
		void *base = SCE_NULL;
		sceKernelGetMemBlockBase(s_patcherUsseUid, &base);
		sceGxmUnmapFragmentUsseMemory(base);
		sceGxmUnmapVertexUsseMemory(base);
		sceKernelFreeMemBlock(s_patcherUsseUid);
	}
	_graphicsFree(s_patcherBufUid);

	sceGxmDestroyRenderTarget(s_renderTarget);
	sceGxmDestroyContext(s_gxmContext);
	sceKernelFreeMemBlock(s_rtMemBlock);

	{
		void *base = SCE_NULL;
		sceKernelGetMemBlockBase(s_fragmentUsseRingUid, &base);
		sceGxmUnmapFragmentUsseMemory(base);
		sceKernelFreeMemBlock(s_fragmentUsseRingUid);
	}
	_graphicsFree(s_fragmentRingUid);
	_graphicsFree(s_vertexRingUid);
	_graphicsFree(s_vdmRingUid);
	free(s_contextHostMem);
	sceGxmTerminate();

	pdDbgPrint("%s:%d: debug: ## %s: FINISHED ##\n", "test_gxm.c", 1361, "oriduru");
	sceKernelLockMutex(s_gxmMutex, 1, SCE_NULL);
	s_gxmRunning = 1;
	sceKernelUnlockMutex(s_gxmMutex, 1);
	return 0;
}

/* ---- Exported GXM Load Test Commands ---- */

int pdTestGxmCmdStart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;
	SceUID thid;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "test_gxm.c", 1381);
		return GXM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		ret = GXM_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "test_gxm.c", 1387, ret, (long)*prmLen);
		*prmLen = 0;
		return ret;
	}
	if (s_gxmThreadId > 0) {
		ret = GXM_ERR_ALREADY_RUNNING;
		pdDbgPrint("%s:%d: error: Already Processing... ret=0x%08x\n", "test_gxm.c", 1393, ret);
		*prmLen = 0;
		return ret;
	}

	ret = pdTestStopSetFramebufThread();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdTestStopSetFramebufThread(), ret=0x%08x\n", "test_gxm.c", 1400, ret);
		*prmLen = 0;
		return ret;
	}

	ret = sceKernelCreateMutex("GxmTestMutex", 0, 0, SCE_NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelCreateMutex(), ret=0x%08x\n", "test_gxm.c", 1408, ret);
		*prmLen = 0;
		return ret;
	}
	s_gxmMutex = ret;

	thid = sceKernelCreateThread("GxmTestThread", _gxmTestThread, 0x10000100, 0x3000u, 0, 0x70000, SCE_NULL);
	if (thid < 0) {
		pdDbgPrint("%s:%d: error: sceKernelCreateThread(), ret=0x%08x\n", "test_gxm.c", 1424, thid);
		*prmLen = 0;
		return thid;
	}

	ret = sceKernelStartThread(thid, 0, SCE_NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelStartThread() failed, ret=%08x\n", "test_gxm.c", 1430, ret);
	} else {
		s_gxmThreadId = thid;
	}
	*prmLen = 0;
	return ret;
}

int pdGxmTestStop(void)
{
	int ret;
	int exitStatus = 0;

	if (s_gxmThreadId < 0) {
		ret = GXM_ERR_ALREADY_STOPPED;
		pdDbgPrint("%s:%d: error: Already Stopping... ret=0x%08x\n", "test_gxm.c", 1480, ret);
		s_gxmThreadId = -1;
		return ret;
	}

	sceKernelLockMutex(s_gxmMutex, 1, SCE_NULL);
	s_gxmRunning = 0;
	sceKernelUnlockMutex(s_gxmMutex, 1);

	ret = sceKernelWaitThreadEnd(s_gxmThreadId, &exitStatus, SCE_NULL);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelWaitThreadEnd(), ret=0x%08x\n", "test_gxm.c", 1490, ret);
	} else {
		int delMtx = sceKernelDeleteMutex(s_gxmMutex);
		if (delMtx < 0)
			pdDbgPrint("%s:%d: error: sceKernelDeleteMutex(), ret=0x%08x\n", "test_gxm.c", 1496, delMtx);

		ret = sceKernelDeleteThread(s_gxmThreadId);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceKernelDeleteThread(), ret=0x%08x\n", "test_gxm.c", 1502, ret);
		} else {
			ret = pdTestSetCurrentFrameBuffer(g_factFbParam[0].base);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdTestSetMainFrameBuffer(), ret=0x%08x\n", "test_gxm.c", 1509, ret);
			} else if (exitStatus < 0) {
				pdDbgPrint("%s:%d: error: GxmTestThread FailExitStatus = %d\n", "test_gxm.c", 1515, ret);
			} else {
				ret = pdTestStartSetFramebufThread();
				if (ret < 0)
					pdDbgPrint("%s:%d: error: pdTestStartSetFramebufThread(), ret=0x%08x\n", "test_gxm.c", 1522, ret);
			}
		}
	}

	s_gxmThreadId = -1;
	return ret;
}

int pdTestGxmCmdStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "test_gxm.c", 1451);
		return GXM_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		ret = GXM_ERR_INVALID_ARG;
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "test_gxm.c", 1457, ret, (long)*prmLen);
	} else {
		ret = pdGxmTestStop();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdGxmTestStop(), ret=0x%08x\n", "test_gxm.c", 1463, ret);
	}
	*prmLen = 0;
	return ret;
}

int pdTestGxmStart(void)
{
	SceUInt8 dummy = 0;
	SceUInt32 len = 0;
	return pdTestGxmCmdStart(&dummy, &len);
}

int pdTestGxmStop(void)
{
	return pdGxmTestStop();
}
