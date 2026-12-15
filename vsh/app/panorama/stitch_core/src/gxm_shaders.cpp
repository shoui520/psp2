#include "stitch_core_internal.h"

extern "C" {
extern const SceGxmProgram g_stitch_warp_f_gxp;
extern const SceGxmProgram g_stitch_warp_v_gxp;
extern const SceGxmProgram g_stitch_tex_f_gxp;
extern const SceGxmProgram g_stitch_tex_v_gxp;
extern const SceGxmProgram g_stitch_line_f_gxp;
extern const SceGxmProgram g_stitch_line_v_gxp;
extern const SceGxmProgram g_stitch_clear_f_gxp;
extern const SceGxmProgram g_stitch_clear_v_gxp;
}

// ============================================================================
// TextureQuadRenderer
// ============================================================================
TextureQuadRenderer::TextureQuadRenderer()
	: m_vertexProgramId(NULL),
	  m_fragmentProgramId(NULL),
	  m_vertexProgram(NULL),
	  m_fragmentProgram(NULL),
	  m_matrixParam(NULL) {
	memset(&m_texture, 0, sizeof(m_texture));
}

TextureQuadRenderer *TextureQuadRenderer::GetInstance() {
	static TextureQuadRenderer s_instance;
	return &s_instance;
}

void TextureQuadRenderer::Init() {
	SceGxmShaderPatcher *patcher = GraphicsContext::GetInstance()->GetShaderPatcher();
	sceGxmShaderPatcherRegisterProgram(patcher, &g_stitch_tex_v_gxp, &m_vertexProgramId);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_stitch_tex_f_gxp, &m_fragmentProgramId);

	m_matrixParam = sceGxmProgramFindParameterByName(&g_stitch_tex_v_gxp, "uMatrix");
	const SceGxmProgramParameter *posParam = sceGxmProgramFindParameterByName(&g_stitch_tex_v_gxp, "aPosition");
	const SceGxmProgramParameter *texParam = sceGxmProgramFindParameterByName(&g_stitch_tex_v_gxp, "aTexcoord");

	SceGxmVertexAttribute attrs[2];
	attrs[0].streamIndex = 0;
	attrs[0].offset = 0;
	attrs[0].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attrs[0].componentCount = 3;
	attrs[0].regIndex = sceGxmProgramParameterGetResourceIndex(posParam);

	attrs[1].streamIndex = 0;
	attrs[1].offset = 12;
	attrs[1].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attrs[1].componentCount = 2;
	attrs[1].regIndex = sceGxmProgramParameterGetResourceIndex(texParam);

	SceGxmVertexStream stream;
	stream.stride = 20;
	stream.indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;

	sceGxmShaderPatcherCreateVertexProgram(patcher, m_vertexProgramId, attrs, 2, &stream, 1, &m_vertexProgram);
	sceGxmShaderPatcherCreateFragmentProgram(
		patcher,
		m_fragmentProgramId,
		SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
		SCE_GXM_MULTISAMPLE_NONE,
		NULL,
		&g_stitch_tex_v_gxp,
		&m_fragmentProgram);

	m_vertexMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_vertexMem.m_size = 80;
	m_vertexMem.m_align = 4096;
	m_vertexMem.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ;
	GraphicsAlloc(&m_vertexMem);

	const float vertices[20] = {
		-0.5f, -0.5f, 0.0f, 0.0f, 1.0f,
		 0.5f, -0.5f, 0.0f, 1.0f, 1.0f,
		-0.5f,  0.5f, 0.0f, 0.0f, 0.0f,
		 0.5f,  0.5f, 0.0f, 1.0f, 0.0f,
	};
	memcpy(m_vertexMem.m_base, vertices, sizeof(vertices));

	m_indexMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_indexMem.m_size = 12;
	m_indexMem.m_align = 4096;
	m_indexMem.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ;
	GraphicsAlloc(&m_indexMem);

	const uint16_t indices[6] = { 0, 1, 2, 2, 1, 3 };
	memcpy(m_indexMem.m_base, indices, sizeof(indices));

	sceGxmTextureInitLinear(&m_texture, NULL, SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR, 640, 480, 1);
	sceGxmTextureSetMagFilter(&m_texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
	sceGxmTextureSetMinFilter(&m_texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
}

void TextureQuadRenderer::Draw(const void *texData, const float *matrix) {
	SceGxmContext *ctx = GraphicsContext::GetInstance()->GetContext();
	sceGxmSetVertexProgram(ctx, m_vertexProgram);
	sceGxmSetFragmentProgram(ctx, m_fragmentProgram);

	void *uniformBuf = NULL;
	sceGxmReserveVertexDefaultUniformBuffer(ctx, &uniformBuf);
	sceGxmSetUniformDataF(uniformBuf, m_matrixParam, 0, 16, matrix);

	sceGxmTextureSetData(&m_texture, texData);
	sceGxmSetFragmentTexture(ctx, 0, &m_texture);
	sceGxmSetVertexStream(ctx, 0, m_vertexMem.m_base);
	sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, m_indexMem.m_base, 6);
}

// ============================================================================
// ClearQuadRenderer
// ============================================================================
ClearQuadRenderer::ClearQuadRenderer()
	: m_vertexProgramId(NULL),
	  m_fragmentProgramId(NULL),
	  m_vertexProgram(NULL),
	  m_fragmentProgram(NULL),
	  m_colorParam(NULL) {
}

ClearQuadRenderer *ClearQuadRenderer::GetInstance() {
	static ClearQuadRenderer s_instance;
	return &s_instance;
}

void ClearQuadRenderer::Init() {
	SceGxmShaderPatcher *patcher = GraphicsContext::GetInstance()->GetShaderPatcher();
	sceGxmShaderPatcherRegisterProgram(patcher, &g_stitch_clear_v_gxp, &m_vertexProgramId);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_stitch_clear_f_gxp, &m_fragmentProgramId);

	m_colorParam = sceGxmProgramFindParameterByName(&g_stitch_clear_f_gxp, "uColor");
	const SceGxmProgramParameter *posParam = sceGxmProgramFindParameterByName(&g_stitch_clear_v_gxp, "aPosition");

	SceGxmVertexAttribute attr;
	attr.streamIndex = 0;
	attr.offset = 0;
	attr.format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attr.componentCount = 2;
	attr.regIndex = sceGxmProgramParameterGetResourceIndex(posParam);

	SceGxmVertexStream stream;
	stream.stride = 8;
	stream.indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;

	sceGxmShaderPatcherCreateVertexProgram(patcher, m_vertexProgramId, &attr, 1, &stream, 1, &m_vertexProgram);
	sceGxmShaderPatcherCreateFragmentProgram(
		patcher,
		m_fragmentProgramId,
		SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
		SCE_GXM_MULTISAMPLE_NONE,
		NULL,
		&g_stitch_clear_v_gxp,
		&m_fragmentProgram);

	m_vertexMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_vertexMem.m_size = 32;
	m_vertexMem.m_align = 4096;
	m_vertexMem.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ;
	GraphicsAlloc(&m_vertexMem);

	const float vertices[8] = {
		-1.0f, -1.0f,
		 1.0f, -1.0f,
		-1.0f,  1.0f,
		 1.0f,  1.0f,
	};
	memcpy(m_vertexMem.m_base, vertices, sizeof(vertices));

	m_indexMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_indexMem.m_size = 12;
	m_indexMem.m_align = 4096;
	m_indexMem.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ;
	GraphicsAlloc(&m_indexMem);

	const uint16_t indices[6] = { 0, 1, 2, 2, 1, 3 };
	memcpy(m_indexMem.m_base, indices, sizeof(indices));
}

void ClearQuadRenderer::Draw(const float *color) {
	SceGxmContext *ctx = GraphicsContext::GetInstance()->GetContext();
	sceGxmSetVertexProgram(ctx, m_vertexProgram);
	sceGxmSetFragmentProgram(ctx, m_fragmentProgram);

	void *uniformBuf = NULL;
	sceGxmReserveFragmentDefaultUniformBuffer(ctx, &uniformBuf);
	sceGxmSetUniformDataF(uniformBuf, m_colorParam, 0, 4, color);

	sceGxmSetVertexStream(ctx, 0, m_vertexMem.m_base);
	sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, m_indexMem.m_base, 6);
}

// ============================================================================
// LineQuadRenderer
// ============================================================================
LineQuadRenderer::LineQuadRenderer()
	: m_vertexProgramId(NULL),
	  m_fragmentProgramId(NULL),
	  m_vertexProgram(NULL),
	  m_fragmentProgram(NULL),
	  m_matrixParam(NULL),
	  m_colorParam(NULL) {
}

LineQuadRenderer *LineQuadRenderer::GetInstance() {
	static LineQuadRenderer s_instance;
	return &s_instance;
}

void LineQuadRenderer::Init() {
	SceGxmShaderPatcher *patcher = GraphicsContext::GetInstance()->GetShaderPatcher();
	sceGxmShaderPatcherRegisterProgram(patcher, &g_stitch_line_v_gxp, &m_vertexProgramId);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_stitch_line_f_gxp, &m_fragmentProgramId);

	m_matrixParam = sceGxmProgramFindParameterByName(&g_stitch_line_v_gxp, "uMatrix");
	m_colorParam = sceGxmProgramFindParameterByName(&g_stitch_line_f_gxp, "uColor");
	const SceGxmProgramParameter *posParam = sceGxmProgramFindParameterByName(&g_stitch_line_v_gxp, "aPosition");

	SceGxmVertexAttribute attr;
	attr.streamIndex = 0;
	attr.offset = 0;
	attr.format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attr.componentCount = 3;
	attr.regIndex = sceGxmProgramParameterGetResourceIndex(posParam);

	SceGxmVertexStream stream;
	stream.stride = 20;
	stream.indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;

	sceGxmShaderPatcherCreateVertexProgram(patcher, m_vertexProgramId, &attr, 1, &stream, 1, &m_vertexProgram);
	sceGxmShaderPatcherCreateFragmentProgram(
		patcher,
		m_fragmentProgramId,
		SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
		SCE_GXM_MULTISAMPLE_NONE,
		NULL,
		&g_stitch_line_v_gxp,
		&m_fragmentProgram);

	m_vertexMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_vertexMem.m_size = 80;
	m_vertexMem.m_align = 4096;
	m_vertexMem.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ;
	GraphicsAlloc(&m_vertexMem);

	const float vertices[20] = {
		-0.5f, -0.5f, 0.0f, 0.0f, 0.0f,
		 0.5f, -0.5f, 0.0f, 0.0f, 0.0f,
		 0.5f,  0.5f, 0.0f, 0.0f, 0.0f,
		-0.5f,  0.5f, 0.0f, 0.0f, 0.0f,
	};
	memcpy(m_vertexMem.m_base, vertices, sizeof(vertices));

	m_indexMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_indexMem.m_size = 16;
	m_indexMem.m_align = 4096;
	m_indexMem.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ;
	GraphicsAlloc(&m_indexMem);

	const uint16_t indices[8] = { 0, 1, 1, 2, 2, 3, 3, 0 };
	memcpy(m_indexMem.m_base, indices, sizeof(indices));
}

void LineQuadRenderer::Draw(const float *color, unsigned int lineWidth, const float *matrix) {
	SceGxmContext *ctx = GraphicsContext::GetInstance()->GetContext();
	sceGxmSetFrontPolygonMode(ctx, SCE_GXM_POLYGON_MODE_LINE);
	sceGxmSetFrontPointLineWidth(ctx, lineWidth);
	sceGxmSetVertexProgram(ctx, m_vertexProgram);
	sceGxmSetFragmentProgram(ctx, m_fragmentProgram);

	void *vertUniformBuf = NULL;
	void *fragUniformBuf = NULL;
	sceGxmReserveVertexDefaultUniformBuffer(ctx, &vertUniformBuf);
	sceGxmReserveFragmentDefaultUniformBuffer(ctx, &fragUniformBuf);
	sceGxmSetUniformDataF(fragUniformBuf, m_colorParam, 0, 4, color);
	sceGxmSetUniformDataF(vertUniformBuf, m_matrixParam, 0, 16, matrix);

	sceGxmSetVertexStream(ctx, 0, m_vertexMem.m_base);
	sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_LINES, SCE_GXM_INDEX_FORMAT_U16, m_indexMem.m_base, 8);
	sceGxmSetFrontPointLineWidth(ctx, 1);
	sceGxmSetFrontPolygonMode(ctx, SCE_GXM_POLYGON_MODE_TRIANGLE_FILL);
}

// ============================================================================
// WarpMapRenderer
// ============================================================================
WarpMapRenderer::WarpMapRenderer()
	: m_vertexProgramId(NULL),
	  m_fragmentProgramId(NULL),
	  m_vertexProgram(NULL),
	  m_fragmentProgram(NULL),
	  m_krInvParam(NULL),
	  m_topLeftParam(NULL),
	  m_imageSizeParam(NULL),
	  m_scaleParam(NULL) {
}

WarpMapRenderer *WarpMapRenderer::GetInstance() {
	static WarpMapRenderer s_instance;
	return &s_instance;
}

void WarpMapRenderer::Init() {
	SceGxmShaderPatcher *patcher = GraphicsContext::GetInstance()->GetShaderPatcher();
	sceGxmShaderPatcherRegisterProgram(patcher, &g_stitch_warp_v_gxp, &m_vertexProgramId);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_stitch_warp_f_gxp, &m_fragmentProgramId);

	m_krInvParam = sceGxmProgramFindParameterByName(&g_stitch_warp_f_gxp, "mKRInv");
	m_topLeftParam = sceGxmProgramFindParameterByName(&g_stitch_warp_f_gxp, "vTopLeft");
	m_imageSizeParam = sceGxmProgramFindParameterByName(&g_stitch_warp_f_gxp, "vImageSize");
	m_scaleParam = sceGxmProgramFindParameterByName(&g_stitch_warp_f_gxp, "fScale");

	const SceGxmProgramParameter *posParam = sceGxmProgramFindParameterByName(&g_stitch_warp_v_gxp, "aPosition");
	const SceGxmProgramParameter *colParam = sceGxmProgramFindParameterByName(&g_stitch_warp_v_gxp, "aColor");

	SceGxmVertexAttribute attrs[2];
	attrs[0].streamIndex = 0;
	attrs[0].offset = 0;
	attrs[0].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attrs[0].componentCount = 2;
	attrs[0].regIndex = sceGxmProgramParameterGetResourceIndex(posParam);

	attrs[1].streamIndex = 0;
	attrs[1].offset = 8;
	attrs[1].format = SCE_GXM_ATTRIBUTE_FORMAT_F32;
	attrs[1].componentCount = 2;
	attrs[1].regIndex = sceGxmProgramParameterGetResourceIndex(colParam);

	SceGxmVertexStream stream;
	stream.stride = 16;
	stream.indexSource = SCE_GXM_INDEX_SOURCE_INDEX_16BIT;

	sceGxmShaderPatcherCreateVertexProgram(patcher, m_vertexProgramId, attrs, 2, &stream, 1, &m_vertexProgram);
	sceGxmShaderPatcherCreateFragmentProgram(
		patcher,
		m_fragmentProgramId,
		SCE_GXM_OUTPUT_REGISTER_FORMAT_FLOAT2,
		SCE_GXM_MULTISAMPLE_NONE,
		NULL,
		&g_stitch_warp_v_gxp,
		&m_fragmentProgram);

	m_vertexMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_vertexMem.m_size = 64;
	m_vertexMem.m_align = 4096;
	m_vertexMem.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ;
	GraphicsAlloc(&m_vertexMem);

	const float vertices[16] = {
		-1.0f, -1.0f, 0.0f, 1.0f,
		 1.0f, -1.0f, 1.0f, 1.0f,
		-1.0f,  1.0f, 0.0f, 0.0f,
		 1.0f,  1.0f, 1.0f, 0.0f,
	};
	memcpy_s(m_vertexMem.m_base, m_vertexMem.m_size, vertices, sizeof(vertices));

	m_indexMem.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE;
	m_indexMem.m_size = 12;
	m_indexMem.m_align = 4096;
	m_indexMem.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ;
	GraphicsAlloc(&m_indexMem);

	const uint16_t indices[6] = { 0, 1, 2, 2, 1, 3 };
	memcpy_s(m_indexMem.m_base, sizeof(indices), indices, sizeof(indices));
}

int WarpMapRenderer::Term() {
	GraphicsFree(&m_indexMem);
	GraphicsFree(&m_vertexMem);
	SceGxmShaderPatcher *patcher = GraphicsContext::GetInstance()->GetShaderPatcher();
	sceGxmShaderPatcherReleaseFragmentProgram(patcher, m_fragmentProgram);
	sceGxmShaderPatcherReleaseVertexProgram(patcher, m_vertexProgram);
	sceGxmShaderPatcherUnregisterProgram(patcher, m_fragmentProgramId);
	return sceGxmShaderPatcherUnregisterProgram(patcher, m_vertexProgramId);
}

void WarpMapRenderer::Draw(const float *krInv, const float *topLeft, const float *imageSize, float scale) {
	SceGxmContext *ctx = GraphicsContext::GetInstance()->GetContext();
	sceGxmSetFrontDepthFunc(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS);
	sceGxmSetBackDepthFunc(ctx, SCE_GXM_DEPTH_FUNC_ALWAYS);
	sceGxmSetVertexProgram(ctx, m_vertexProgram);
	sceGxmSetFragmentProgram(ctx, m_fragmentProgram);

	void *uniformBuf = NULL;
	sceGxmReserveFragmentDefaultUniformBuffer(ctx, &uniformBuf);
	sceGxmSetUniformDataF(uniformBuf, m_krInvParam, 0, 9, krInv);
	sceGxmSetUniformDataF(uniformBuf, m_topLeftParam, 0, 2, topLeft);
	sceGxmSetUniformDataF(uniformBuf, m_imageSizeParam, 0, 2, imageSize);
	sceGxmSetUniformDataF(uniformBuf, m_scaleParam, 0, 1, &scale);

	sceGxmSetVertexStream(ctx, 0, m_vertexMem.m_base);
	sceGxmDraw(ctx, SCE_GXM_PRIMITIVE_TRIANGLES, SCE_GXM_INDEX_FORMAT_U16, m_indexMem.m_base, 6);
}
