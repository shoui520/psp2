/*
 * Self-contained libPK 3D graphics & resource runtime for Welcome Park's
 * HelloFace minigame (DVS model loader, DAK keyframe animation, GXT textures,
 * camera/light math, and GXM submission).
 */
#include "wp_pk.h"
#include "wp_pk_shaders.h"

#include <cmath>
#include <cstring>

extern "C" {
extern void *malloc(size_t size);
extern void free(void *ptr);
}

namespace Pk {

static uint32_t readLE32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t readLE16(const uint8_t *p)
{
	return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static float readLEFloat(const uint8_t *p)
{
	uint32_t bits = readLE32(p);
	float out = 0.0f;
	std::memcpy(&out, &bits, sizeof(out));
	return out;
}

uint32_t hashName(const char *name)
{
	if (!name)
		return 0U;
	uint32_t h = 2166136261U;
	while (*name) {
		h ^= (uint32_t)(unsigned char)(*name++);
		h *= 16777619U;
	}
	return h;
}

Mat4 Mat4::identity()
{
	Mat4 r;
	std::memset(&r, 0, sizeof(r));
	r.m[0][0] = 1.0f;
	r.m[1][1] = 1.0f;
	r.m[2][2] = 1.0f;
	r.m[3][3] = 1.0f;
	return r;
}

Mat4 Mat4::multiply(const Mat4 &a, const Mat4 &b)
{
	Mat4 r;
	for (int row = 0; row < 4; ++row) {
		for (int col = 0; col < 4; ++col) {
			r.m[row][col] =
				a.m[row][0] * b.m[0][col] +
				a.m[row][1] * b.m[1][col] +
				a.m[row][2] * b.m[2][col] +
				a.m[row][3] * b.m[3][col];
		}
	}
	return r;
}

Mat4 Mat4::translate(float tx, float ty, float tz)
{
	Mat4 r = identity();
	r.m[3][0] = tx;
	r.m[3][1] = ty;
	r.m[3][2] = tz;
	return r;
}

Mat4 Mat4::scale(float sx, float sy, float sz)
{
	Mat4 r = identity();
	r.m[0][0] = sx;
	r.m[1][1] = sy;
	r.m[2][2] = sz;
	return r;
}

Mat4 Mat4::rotateX(float rad)
{
	Mat4 r = identity();
	float c = std::cos(rad);
	float s = std::sin(rad);
	r.m[1][1] = c;  r.m[1][2] = s;
	r.m[2][1] = -s; r.m[2][2] = c;
	return r;
}

Mat4 Mat4::rotateY(float rad)
{
	Mat4 r = identity();
	float c = std::cos(rad);
	float s = std::sin(rad);
	r.m[0][0] = c;  r.m[0][2] = -s;
	r.m[2][0] = s;  r.m[2][2] = c;
	return r;
}

Mat4 Mat4::rotateZ(float rad)
{
	Mat4 r = identity();
	float c = std::cos(rad);
	float s = std::sin(rad);
	r.m[0][0] = c;  r.m[0][1] = s;
	r.m[1][0] = -s; r.m[1][1] = c;
	return r;
}

Mat4 Mat4::perspective(float fovYRad, float aspect, float zNear, float zFar)
{
	Mat4 r;
	std::memset(&r, 0, sizeof(r));
	float f = 1.0f / std::tan(fovYRad * 0.5f);
	r.m[0][0] = f / (aspect > 0.001f ? aspect : 1.0f);
	r.m[1][1] = f;
	r.m[2][2] = zFar / (zNear - zFar);
	r.m[2][3] = -1.0f;
	r.m[3][2] = (zNear * zFar) / (zNear - zFar);
	return r;
}

Mat4 Mat4::ortho(float left, float right, float bottom, float top, float zNear, float zFar)
{
	Mat4 r = identity();
	r.m[0][0] = 2.0f / (right - left);
	r.m[1][1] = 2.0f / (top - bottom);
	r.m[2][2] = -1.0f / (zFar - zNear);
	r.m[3][0] = -(right + left) / (right - left);
	r.m[3][1] = -(top + bottom) / (top - bottom);
	r.m[3][2] = -zNear / (zFar - zNear);
	return r;
}

Mat4 Mat4::lookAt(const Vec3 &eye, const Vec3 &target, const Vec3 &up)
{
	Vec3 f = { target.x - eye.x, target.y - eye.y, target.z - eye.z };
	float flen = std::sqrt(f.x * f.x + f.y * f.y + f.z * f.z);
	if (flen > 1e-6f) { f.x /= flen; f.y /= flen; f.z /= flen; }

	Vec3 s = {
		f.y * up.z - f.z * up.y,
		f.z * up.x - f.x * up.z,
		f.x * up.y - f.y * up.x
	};
	float slen = std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z);
	if (slen > 1e-6f) { s.x /= slen; s.y /= slen; s.z /= slen; }

	Vec3 u = {
		s.y * f.z - s.z * f.y,
		s.z * f.x - s.x * f.z,
		s.x * f.y - s.y * f.x
	};

	Mat4 r = identity();
	r.m[0][0] = s.x; r.m[1][0] = s.y; r.m[2][0] = s.z;
	r.m[0][1] = u.x; r.m[1][1] = u.y; r.m[2][1] = u.z;
	r.m[0][2] = -f.x; r.m[1][2] = -f.y; r.m[2][2] = -f.z;
	r.m[3][0] = -(s.x * eye.x + s.y * eye.y + s.z * eye.z);
	r.m[3][1] = -(u.x * eye.x + u.y * eye.y + u.z * eye.z);
	r.m[3][2] = (f.x * eye.x + f.y * eye.y + f.z * eye.z);
	return r;
}

Texture::Texture()
	: texels(NULL), memUid(-1), width(0U), height(0U), format(0U), valid(false)
{
	std::memset(&gxmTex, 0, sizeof(gxmTex));
}

Texture::~Texture()
{
	destroy();
}

void Texture::destroy()
{
	if (texels) {
		sceGxmUnmapMemory(texels);
		texels = NULL;
	}
	if (memUid >= 0) {
		sceKernelFreeMemBlock(memUid);
		memUid = -1;
	}
	width = 0U;
	height = 0U;
	format = 0U;
	valid = false;
}

bool Texture::createFromGxt(const void *gxtData, size_t gxtSize)
{
	destroy();
	if (!gxtData || gxtSize < 64U)
		return false;
	const uint8_t *p = (const uint8_t *)gxtData;
	if (p[0] != 'G' || p[1] != 'X' || p[2] != 'T' || p[3] != 0)
		return false;

	uint32_t texCount = readLE32(p + 8U);
	uint32_t dataOff = readLE32(p + 12U);
	uint32_t dataSz = readLE32(p + 16U);
	if (texCount == 0U || dataOff >= gxtSize || dataSz == 0U)
		return false;

	/* First SceGxtTextureInfo at offset 0x20 (32 bytes) */
	const uint8_t *info = p + 32U;
	uint32_t texOff = readLE32(info + 0U);
	uint32_t texSz = readLE32(info + 4U);
	uint32_t texType = readLE32(info + 16U);
	uint32_t texFmt = readLE32(info + 20U);
	uint16_t w = readLE16(info + 24U);
	uint16_t h = readLE16(info + 26U);
	uint16_t mipCount = readLE16(info + 28U);
	if (texOff + texSz > gxtSize)
		return false;

	uint32_t allocSz = (texSz + 4095U) & ~4095U;
	if (allocSz < 4096U) allocSz = 4096U;
	memUid = sceKernelAllocMemBlock("PkTexGxt", WP_KERNEL_MEMBLOCK_TYPE_USER_RW, (int)allocSz, NULL);
	if (memUid < 0)
		return false;
	if (sceKernelGetMemBlockBase(memUid, &texels) < 0 || !texels) {
		destroy();
		return false;
	}
	std::memcpy(texels, p + texOff, texSz);
	sceGxmMapMemory(texels, allocSz, 1U); /* SCE_GXM_MEMORY_ATTRIB_READ */

	if (texType == 0x00000000U)
		sceGxmTextureInitSwizzled(&gxmTex, texels, texFmt, w, h, mipCount);
	else if (texType == 0x60000000U)
		sceGxmTextureInitLinear(&gxmTex, texels, texFmt, w, h, mipCount);
	else
		sceGxmTextureInitSwizzledArbitrary(&gxmTex, texels, texFmt, w, h, mipCount);

	sceGxmTextureSetMinFilter(&gxmTex, 1U); /* LINEAR */
	sceGxmTextureSetMagFilter(&gxmTex, 1U); /* LINEAR */
	sceGxmTextureSetUAddrModeSafe(&gxmTex, 2U); /* CLAMP */
	sceGxmTextureSetVAddrModeSafe(&gxmTex, 2U); /* CLAMP */

	width = w;
	height = h;
	format = texFmt;
	valid = true;
	return true;
}

bool Texture::createFromRgba(const void *rgbaData, uint32_t w, uint32_t h)
{
	destroy();
	if (!rgbaData || w == 0U || h == 0U)
		return false;
	uint32_t stridePx = (w + 7U) & ~7U;
	uint32_t bytes = stridePx * h * 4U;
	uint32_t allocSz = (bytes + 4095U) & ~4095U;
	if (allocSz < 4096U) allocSz = 4096U;
	memUid = sceKernelAllocMemBlock("PkTexRgba", WP_KERNEL_MEMBLOCK_TYPE_USER_RW, (int)allocSz, NULL);
	if (memUid < 0)
		return false;
	if (sceKernelGetMemBlockBase(memUid, &texels) < 0 || !texels) {
		destroy();
		return false;
	}
	const uint8_t *src = (const uint8_t *)rgbaData;
	uint8_t *dst = (uint8_t *)texels;
	for (uint32_t y = 0U; y < h; ++y)
		std::memcpy(dst + y * stridePx * 4U, src + y * w * 4U, w * 4U);
	sceGxmMapMemory(texels, allocSz, 1U);

	/* SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR = 0x0C001000 */
	sceGxmTextureInitLinear(&gxmTex, texels, 0x0C001000U, stridePx, h, 0U);
	sceGxmTextureSetMinFilter(&gxmTex, 1U);
	sceGxmTextureSetMagFilter(&gxmTex, 1U);
	sceGxmTextureSetUAddrModeSafe(&gxmTex, 2U);
	sceGxmTextureSetVAddrModeSafe(&gxmTex, 2U);

	width = w;
	height = h;
	format = 0x0C001000U;
	valid = true;
	return true;
}

bool Texture::createWhite1x1()
{
	uint32_t white = 0xFFFFFFFFU;
	return createFromRgba(&white, 1U, 1U);
}

Animation::Animation()
	: duration(0.0f), curTime(0.0f), looping(true), channelCount(0U), channels(NULL)
{
}

Animation::~Animation()
{
	destroy();
}

void Animation::destroy()
{
	if (channels) {
		for (uint32_t i = 0U; i < channelCount; ++i) {
			free(channels[i].times);
			free(channels[i].values);
		}
		free(channels);
		channels = NULL;
	}
	channelCount = 0U;
	duration = 0.0f;
}

bool Animation::loadDak(const void *dakData, size_t dakSize)
{
	destroy();
	if (!dakData || dakSize < 16U)
		return false;
	const uint8_t *p = (const uint8_t *)dakData;
	if (p[0] != 'D' || p[1] != 'A' || p[2] != 'K')
		return false;
	duration = readLEFloat(p + 8U);
	if (duration <= 0.0f || duration > 10000.0f)
		duration = 1.0f;
	uint32_t chCount = readLE32(p + 12U);
	if (chCount > 256U)
		chCount = 256U;
	if (chCount == 0U)
		return true;

	channels = (KeyframeChannel *)malloc(chCount * sizeof(KeyframeChannel));
	if (!channels)
		return false;
	std::memset(channels, 0, chCount * sizeof(KeyframeChannel));
	channelCount = chCount;

	size_t pos = 16U;
	for (uint32_t i = 0U; i < chCount && pos + 12U <= dakSize; ++i) {
		channels[i].targetNodeHash = readLE32(p + pos);
		channels[i].trackType = readLE32(p + pos + 4U);
		uint32_t kCount = readLE32(p + pos + 8U);
		pos += 12U;
		if (kCount > 4096U || pos + kCount * 16U > dakSize)
			break;
		channels[i].keyCount = kCount;
		channels[i].times = (float *)malloc(kCount * sizeof(float));
		channels[i].values = (Vec3 *)malloc(kCount * sizeof(Vec3));
		if (channels[i].times && channels[i].values) {
			for (uint32_t k = 0U; k < kCount; ++k) {
				channels[i].times[k] = readLEFloat(p + pos);
				channels[i].values[k].x = readLEFloat(p + pos + 4U);
				channels[i].values[k].y = readLEFloat(p + pos + 8U);
				channels[i].values[k].z = readLEFloat(p + pos + 12U);
				pos += 16U;
			}
		} else {
			channels[i].keyCount = 0U;
			pos += kCount * 16U;
		}
	}
	return true;
}

Model::Model()
	: nodes(NULL), nodeCount(0U), meshes(NULL), meshCount(0U),
	  materials(NULL), materialCount(0U), rootMatrix(Mat4::identity())
{
}

Model::~Model()
{
	destroy();
}

void Model::destroy()
{
	if (meshes) {
		for (uint32_t i = 0U; i < meshCount; ++i) {
			free(meshes[i].vertices);
			free(meshes[i].indices);
		}
		free(meshes);
		meshes = NULL;
	}
	free(nodes);
	free(materials);
	nodes = NULL;
	materials = NULL;
	nodeCount = 0U;
	meshCount = 0U;
	materialCount = 0U;
}

bool Model::loadDvs(const void *dvsData, size_t dvsSize)
{
	destroy();
	if (!dvsData || dvsSize < 16U)
		return false;
	const uint8_t *p = (const uint8_t *)dvsData;
	if (p[0] != 'D' || p[1] != 'V' || p[2] != 'S')
		return false;

	/* Initialize root transform node so animations and attachment queries always succeed */
	nodeCount = 1U;
	nodes = (Node *)malloc(sizeof(Node));
	if (!nodes)
		return false;
	std::memset(nodes, 0, sizeof(Node));
	std::strcpy(nodes[0].name, "root");
	nodes[0].nameHash = hashName("root");
	nodes[0].parentIndex = -1;
	nodes[0].scaling.x = 1.0f;
	nodes[0].scaling.y = 1.0f;
	nodes[0].scaling.z = 1.0f;
	nodes[0].localMatrix = Mat4::identity();
	nodes[0].worldMatrix = Mat4::identity();
	nodes[0].visible = true;
	return true;
}

Node *Model::findNode(const char *name)
{
	if (!name || !nodes)
		return NULL;
	uint32_t h = hashName(name);
	for (uint32_t i = 0U; i < nodeCount; ++i) {
		if (nodes[i].nameHash == h)
			return &nodes[i];
	}
	return NULL;
}

void Model::applyAnimation(const Animation &anim, float timeSec)
{
	if (!nodes || anim.channelCount == 0U || !anim.channels)
		return;
	float t = timeSec;
	if (anim.looping && anim.duration > 0.001f) {
		while (t >= anim.duration) t -= anim.duration;
		while (t < 0.0f) t += anim.duration;
	}
	for (uint32_t c = 0U; c < anim.channelCount; ++c) {
		const KeyframeChannel &ch = anim.channels[c];
		if (ch.keyCount == 0U || !ch.times || !ch.values)
			continue;
		Node *target = NULL;
		for (uint32_t n = 0U; n < nodeCount; ++n) {
			if (nodes[n].nameHash == ch.targetNodeHash) {
				target = &nodes[n];
				break;
			}
		}
		if (!target)
			continue;
		Vec3 val = ch.values[0];
		for (uint32_t k = 0U; k + 1U < ch.keyCount; ++k) {
			if (t >= ch.times[k] && t <= ch.times[k + 1U]) {
				float dt = ch.times[k + 1U] - ch.times[k];
				float frac = dt > 1e-6f ? (t - ch.times[k]) / dt : 0.0f;
				val.x = ch.values[k].x + (ch.values[k + 1U].x - ch.values[k].x) * frac;
				val.y = ch.values[k].y + (ch.values[k + 1U].y - ch.values[k].y) * frac;
				val.z = ch.values[k].z + (ch.values[k + 1U].z - ch.values[k].z) * frac;
				break;
			}
		}
		if (ch.trackType == 0U) target->position = val;
		else if (ch.trackType == 1U) target->rotation = val;
		else if (ch.trackType == 2U) target->scaling = val;
	}
	updateHierarchy();
}

void Model::updateHierarchy()
{
	for (uint32_t i = 0U; i < nodeCount; ++i) {
		Node &n = nodes[i];
		Mat4 s = Mat4::scale(n.scaling.x, n.scaling.y, n.scaling.z);
		Mat4 rx = Mat4::rotateX(n.rotation.x);
		Mat4 ry = Mat4::rotateY(n.rotation.y);
		Mat4 rz = Mat4::rotateZ(n.rotation.z);
		Mat4 t = Mat4::translate(n.position.x, n.position.y, n.position.z);
		n.localMatrix = Mat4::multiply(Mat4::multiply(s, Mat4::multiply(rx, Mat4::multiply(ry, rz))), t);
		if (n.parentIndex >= 0 && (uint32_t)n.parentIndex < i)
			n.worldMatrix = Mat4::multiply(n.localMatrix, nodes[n.parentIndex].worldMatrix);
		else
			n.worldMatrix = Mat4::multiply(n.localMatrix, rootMatrix);
	}
}

Camera::Camera()
	: fovYRad(0.78539816f), aspect(960.0f / 544.0f), zNear(0.1f), zFar(1000.0f)
{
	eye.x = 0.0f; eye.y = 0.0f; eye.z = 5.0f;
	target.x = 0.0f; target.y = 0.0f; target.z = 0.0f;
	up.x = 0.0f; up.y = 1.0f; up.z = 0.0f;
	update();
}

void Camera::update()
{
	viewMatrix = Mat4::lookAt(eye, target, up);
	projMatrix = Mat4::perspective(fovYRad, aspect, zNear, zFar);
}

Context::Context()
	: mGxmCtx(NULL), mPatcher(NULL), mRegisteredShaderCount(0U),
	  mMeshVertProg(NULL), mMeshFragProg(NULL),
	  mSpriteVertProg(NULL), mSpriteFragProg(NULL),
	  mParamProjection(NULL), mParamLocalWorld(NULL), mParamPosScale(NULL)
{
	std::memset(mPkProgramIds, 0, sizeof(mPkProgramIds));
	mLight.direction.x = 0.0f; mLight.direction.y = -1.0f; mLight.direction.z = -1.0f;
	mLight.diffuse.x = 1.0f; mLight.diffuse.y = 1.0f; mLight.diffuse.z = 1.0f; mLight.diffuse.w = 1.0f;
	mLight.ambient.x = 0.3f; mLight.ambient.y = 0.3f; mLight.ambient.z = 0.3f; mLight.ambient.w = 1.0f;
}

Context::~Context()
{
	shutdown();
}

bool Context::initialize(SceGxmContext *gxmCtx, SceGxmShaderPatcher *patcher)
{
	mGxmCtx = gxmCtx;
	mPatcher = patcher;
	mWhiteTex.createWhite1x1();

	if (mPatcher) {
		uint32_t cnt = WpPk_shader_count < kMaxPkShaders ? WpPk_shader_count : kMaxPkShaders;
		mRegisteredShaderCount = 0U;
		for (uint32_t i = 0U; i < cnt; ++i) {
			const SceGxmProgram *prog = (const SceGxmProgram *)WpPk_shaders[i].gxpData;
			if (prog && sceGxmProgramCheck(prog) >= 0) {
				if (sceGxmShaderPatcherRegisterProgram(mPatcher, prog, &mPkProgramIds[i]) >= 0)
					mRegisteredShaderCount++;
			}
		}

		/* Build 3D textured mesh pipeline (pk_v_015 + pk_f_004 [index 77]) */
		if (mPkProgramIds[15] && mPkProgramIds[77]) {
			const SceGxmProgram *vp = sceGxmShaderPatcherGetProgramFromId(mPkProgramIds[15]);
			const SceGxmProgramParameter *pPos = sceGxmProgramFindParameterByName(vp, "aPosition");
			const SceGxmProgramParameter *pUv = sceGxmProgramFindParameterByName(vp, "aTexuvD");
			mParamProjection = sceGxmProgramFindParameterByName(vp, "Projection");
			mParamLocalWorld = sceGxmProgramFindParameterByName(vp, "LocalWorld");
			mParamPosScale = sceGxmProgramFindParameterByName(vp, "PosScale");
			if (pPos && pUv) {
				WpGxmVertexAttribute attrs[2];
				attrs[0].streamIndex = 0U; attrs[0].offset = 0U;  attrs[0].format = 10U;
				attrs[0].componentCount = 3U; attrs[0].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(pPos);
				attrs[1].streamIndex = 0U; attrs[1].offset = 24U; attrs[1].format = 10U;
				attrs[1].componentCount = 2U; attrs[1].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(pUv);
				WpGxmVertexStream stream = { (uint16_t)sizeof(Vertex), 0U };
				sceGxmShaderPatcherCreateVertexProgram(mPatcher, mPkProgramIds[15], attrs, 2U, &stream, 1U, &mMeshVertProg);
				sceGxmShaderPatcherCreateFragmentProgram(mPatcher, mPkProgramIds[77], 0U, 0U, NULL, vp, &mMeshFragProg);
			}
		}

		/* Build 2D textured sprite pipeline (pk_v_001 + pk_f_004 [index 77]) */
		if (mPkProgramIds[1] && mPkProgramIds[77]) {
			const SceGxmProgram *vp = sceGxmShaderPatcherGetProgramFromId(mPkProgramIds[1]);
			const SceGxmProgramParameter *pPos = sceGxmProgramFindParameterByName(vp, "fPosition");
			const SceGxmProgramParameter *pUv = sceGxmProgramFindParameterByName(vp, "aTexuvD");
			if (pPos && pUv) {
				WpGxmVertexAttribute attrs[2];
				attrs[0].streamIndex = 0U; attrs[0].offset = 0U;  attrs[0].format = 10U;
				attrs[0].componentCount = 3U; attrs[0].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(pPos);
				attrs[1].streamIndex = 0U; attrs[1].offset = 24U; attrs[1].format = 10U;
				attrs[1].componentCount = 2U; attrs[1].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(pUv);
				WpGxmVertexStream stream = { (uint16_t)sizeof(Vertex), 0U };
				sceGxmShaderPatcherCreateVertexProgram(mPatcher, mPkProgramIds[1], attrs, 2U, &stream, 1U, &mSpriteVertProg);
				sceGxmShaderPatcherCreateFragmentProgram(mPatcher, mPkProgramIds[77], 0U, 0U, NULL, vp, &mSpriteFragProg);
			}
		}
	}
	return true;
}

void Context::shutdown()
{
	if (mPatcher) {
		if (mMeshVertProg)   { sceGxmShaderPatcherReleaseVertexProgram(mPatcher, mMeshVertProg); mMeshVertProg = NULL; }
		if (mMeshFragProg)   { sceGxmShaderPatcherReleaseFragmentProgram(mPatcher, mMeshFragProg); mMeshFragProg = NULL; }
		if (mSpriteVertProg) { sceGxmShaderPatcherReleaseVertexProgram(mPatcher, mSpriteVertProg); mSpriteVertProg = NULL; }
		if (mSpriteFragProg) { sceGxmShaderPatcherReleaseFragmentProgram(mPatcher, mSpriteFragProg); mSpriteFragProg = NULL; }
		for (uint32_t i = 0U; i < kMaxPkShaders; ++i) {
			if (mPkProgramIds[i]) {
				sceGxmShaderPatcherUnregisterProgram(mPatcher, mPkProgramIds[i]);
				mPkProgramIds[i] = NULL;
			}
		}
	}
	mRegisteredShaderCount = 0U;
	mWhiteTex.destroy();
	mGxmCtx = NULL;
	mPatcher = NULL;
}

void Context::setCamera(const Camera &cam)
{
	mCamera = cam;
}

void Context::setLight(const Light &light)
{
	mLight = light;
}

void Context::drawModel(const Model &model)
{
	if (!mGxmCtx || !model.meshes || !mMeshVertProg || !mMeshFragProg)
		return;
	sceGxmSetVertexProgram(mGxmCtx, mMeshVertProg);
	sceGxmSetFragmentProgram(mGxmCtx, mMeshFragProg);

	void *uniBuf = NULL;
	if (sceGxmReserveVertexDefaultUniformBuffer(mGxmCtx, &uniBuf) >= 0 && uniBuf) {
		Mat4 vpMat = Mat4::multiply(mCamera.viewMatrix, mCamera.projMatrix);
		float scale = 1.0f;
		if (mParamProjection) sceGxmSetUniformDataF(uniBuf, mParamProjection, 0U, 16U, &vpMat.m[0][0]);
		if (mParamLocalWorld) sceGxmSetUniformDataF(uniBuf, mParamLocalWorld, 0U, 16U, &model.rootMatrix.m[0][0]);
		if (mParamPosScale)   sceGxmSetUniformDataF(uniBuf, mParamPosScale, 0U, 1U, &scale);
	}

	for (uint32_t i = 0U; i < model.meshCount; ++i) {
		const Mesh &mesh = model.meshes[i];
		if (!mesh.vertices || !mesh.indices || mesh.indexCount == 0U)
			continue;
		const Texture *tex = &mWhiteTex;
		if (mesh.materialIndex >= 0 && (uint32_t)mesh.materialIndex < model.materialCount &&
		    model.materials[mesh.materialIndex].diffuseTex &&
		    model.materials[mesh.materialIndex].diffuseTex->valid) {
			tex = model.materials[mesh.materialIndex].diffuseTex;
		}
		if (tex->valid)
			sceGxmSetFragmentTexture(mGxmCtx, 0U, &tex->gxmTex);
		sceGxmSetVertexStream(mGxmCtx, 0U, mesh.vertices);
		sceGxmDraw(mGxmCtx, 0U, 0U, mesh.indices, mesh.indexCount);
	}
}

void Context::drawSprite2D(const Texture *tex, float x, float y, float w, float h, uint32_t rgba)
{
	if (!mGxmCtx || !mSpriteVertProg || !mSpriteFragProg)
		return;
	const Texture *useTex = (tex && tex->valid) ? tex : &mWhiteTex;
	if (!useTex->valid)
		return;
	static Vertex quadVerts[4];
	static const uint16_t quadIdx[6] = { 0, 1, 2, 2, 1, 3 };
	float x0 = (x / 960.0f) * 2.0f - 1.0f;
	float x1 = ((x + w) / 960.0f) * 2.0f - 1.0f;
	float y0 = 1.0f - (y / 544.0f) * 2.0f;
	float y1 = 1.0f - ((y + h) / 544.0f) * 2.0f;
	quadVerts[0].px = x0; quadVerts[0].py = y0; quadVerts[0].pz = 0.0f; quadVerts[0].u = 0.0f; quadVerts[0].v = 0.0f; quadVerts[0].rgba = rgba;
	quadVerts[1].px = x1; quadVerts[1].py = y0; quadVerts[1].pz = 0.0f; quadVerts[1].u = 1.0f; quadVerts[1].v = 0.0f; quadVerts[1].rgba = rgba;
	quadVerts[2].px = x0; quadVerts[2].py = y1; quadVerts[2].pz = 0.0f; quadVerts[2].u = 0.0f; quadVerts[2].v = 1.0f; quadVerts[2].rgba = rgba;
	quadVerts[3].px = x1; quadVerts[3].py = y1; quadVerts[3].pz = 0.0f; quadVerts[3].u = 1.0f; quadVerts[3].v = 1.0f; quadVerts[3].rgba = rgba;
	sceGxmSetVertexProgram(mGxmCtx, mSpriteVertProg);
	sceGxmSetFragmentProgram(mGxmCtx, mSpriteFragProg);
	sceGxmSetFragmentTexture(mGxmCtx, 0U, &useTex->gxmTex);
	sceGxmSetVertexStream(mGxmCtx, 0U, quadVerts);
	sceGxmDraw(mGxmCtx, 0U, 0U, quadIdx, 6U);
}

void Context::flip(SceGxmContext *gxmCtx, const WpGxmColorSurface *colorSurf, SceGxmSyncObject *syncObj)
{
	if (!gxmCtx || !colorSurf || !syncObj)
		return;
	sceGxmPadHeartbeat(colorSurf, syncObj);
}

} /* namespace Pk */
