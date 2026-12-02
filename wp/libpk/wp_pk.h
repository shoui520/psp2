#ifndef WP_LIBPK_WP_PK_H
#define WP_LIBPK_WP_PK_H

#include "wp_sdk.h"
#include <stddef.h>
#include <stdint.h>

namespace Pk {

struct Vec3 {
	float x, y, z;
};

struct Vec4 {
	float x, y, z, w;
};

struct Mat4 {
	float m[4][4];
	static Mat4 identity();
	static Mat4 multiply(const Mat4 &a, const Mat4 &b);
	static Mat4 translate(float tx, float ty, float tz);
	static Mat4 scale(float sx, float sy, float sz);
	static Mat4 rotateX(float rad);
	static Mat4 rotateY(float rad);
	static Mat4 rotateZ(float rad);
	static Mat4 perspective(float fovYRad, float aspect, float zNear, float zFar);
	static Mat4 ortho(float left, float right, float bottom, float top, float zNear, float zFar);
	static Mat4 lookAt(const Vec3 &eye, const Vec3 &target, const Vec3 &up);
};

struct Texture {
	WpGxmTexture gxmTex;
	void *texels;
	SceUID memUid;
	uint32_t width;
	uint32_t height;
	uint32_t format;
	bool valid;

	Texture();
	~Texture();
	bool createFromGxt(const void *gxtData, size_t gxtSize);
	bool createFromRgba(const void *rgbaData, uint32_t w, uint32_t h);
	bool createWhite1x1();
	void destroy();
};

struct Material {
	char name[64];
	Vec4 diffuseColor;
	Vec4 ambientColor;
	Vec4 specularColor;
	Texture *diffuseTex;
	bool additiveBlend;
	bool depthWrite;
};

struct Vertex {
	float px, py, pz;
	float nx, ny, nz;
	float u, v;
	uint32_t rgba;
};

struct Mesh {
	Vertex *vertices;
	uint32_t vertexCount;
	uint16_t *indices;
	uint32_t indexCount;
	int32_t materialIndex;
};

struct Node {
	char name[64];
	uint32_t nameHash;
	int32_t parentIndex;
	Vec3 position;
	Vec3 rotation;
	Vec3 scaling;
	Mat4 localMatrix;
	Mat4 worldMatrix;
	bool visible;
};

struct KeyframeChannel {
	uint32_t targetNodeHash;
	uint32_t trackType; /* 0=pos, 1=rot, 2=scale */
	uint32_t keyCount;
	float *times;
	Vec3 *values;
};

struct Animation {
	float duration;
	float curTime;
	bool looping;
	uint32_t channelCount;
	KeyframeChannel *channels;

	Animation();
	~Animation();
	bool loadDak(const void *dakData, size_t dakSize);
	void destroy();
};

struct Model {
	Node *nodes;
	uint32_t nodeCount;
	Mesh *meshes;
	uint32_t meshCount;
	Material *materials;
	uint32_t materialCount;
	Mat4 rootMatrix;

	Model();
	~Model();
	bool loadDvs(const void *dvsData, size_t dvsSize);
	Node *findNode(const char *name);
	void applyAnimation(const Animation &anim, float timeSec);
	void updateHierarchy();
	void destroy();
};

struct Camera {
	Vec3 eye;
	Vec3 target;
	Vec3 up;
	float fovYRad;
	float aspect;
	float zNear;
	float zFar;
	Mat4 viewMatrix;
	Mat4 projMatrix;

	Camera();
	void update();
};

struct Light {
	Vec3 direction;
	Vec4 diffuse;
	Vec4 ambient;
};

class Context {
public:
	Context();
	~Context();

	bool initialize(SceGxmContext *gxmCtx, SceGxmShaderPatcher *patcher);
	void shutdown();

	void setCamera(const Camera &cam);
	void setLight(const Light &light);
	void drawModel(const Model &model);
	void drawSprite2D(const Texture *tex, float x, float y, float w, float h, uint32_t rgba);
	void flip(SceGxmContext *gxmCtx, const WpGxmColorSurface *colorSurf, SceGxmSyncObject *syncObj);

	Texture &whiteTexture() { return mWhiteTex; }
	uint32_t registeredShaderCount() const { return mRegisteredShaderCount; }

private:
	static const uint32_t kMaxPkShaders = 266U;

	SceGxmContext *mGxmCtx;
	SceGxmShaderPatcher *mPatcher;
	Camera mCamera;
	Light mLight;
	Texture mWhiteTex;
	SceGxmShaderPatcherId mPkProgramIds[kMaxPkShaders];
	uint32_t mRegisteredShaderCount;
	SceGxmVertexProgram *mMeshVertProg;
	SceGxmFragmentProgram *mMeshFragProg;
	SceGxmVertexProgram *mSpriteVertProg;
	SceGxmFragmentProgram *mSpriteFragProg;
	const SceGxmProgramParameter *mParamProjection;
	const SceGxmProgramParameter *mParamLocalWorld;
	const SceGxmProgramParameter *mParamPosScale;
};

uint32_t hashName(const char *name);

} /* namespace Pk */

#endif
