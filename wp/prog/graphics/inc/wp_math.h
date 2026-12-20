#pragma once

#include <math.h>

// 3D math primitives used throughout the Welcome Park graphics/UI code.
// Vectors carry a fourth component (w) alongside x/y/z; matrices are 4x4
// column-major and quaternions are stored as (x, y, z, w).

struct WpVec4 {
	float x;
	float y;
	float z;
	float w;
};

struct WpMat4 {
	float m[16];
};

struct WpQuat {
	float x;
	float y;
	float z;
	float w;
};

WpVec4 *wpVec4Init(WpVec4 *v);
WpVec4 *wpVec4Scale(WpVec4 *out, const WpVec4 *v, float s);
WpMat4 *wpMat4Identity(WpMat4 *m);
WpVec4 *wpVec4Set(WpVec4 *v, float x, float y, float z, float w);
WpVec4 *wpVec4Copy(WpVec4 *out, const WpVec4 *v);
float *wpFloatArrayAt(float *base, int index);
float wpVec4Normalize(WpVec4 *v);
float wpVec4Length(const WpVec4 *v);
float wpVec4Dot(const WpVec4 *a, const WpVec4 *b);
WpVec4 *wpVec4Cross(WpVec4 *out, const WpVec4 *a, const WpVec4 *b);
WpVec4 *wpVec4Mul(WpVec4 *out, const WpVec4 *v, float s);
WpVec4 *wpVec4Add(WpVec4 *out, const WpVec4 *a, const WpVec4 *b);
WpVec4 *wpVec4Sub(WpVec4 *out, const WpVec4 *a, const WpVec4 *b);
WpVec4 *wpVec4AddTo(WpVec4 *a, const WpVec4 *b);
WpVec4 *wpVec4ScaleTo(WpVec4 *v, float s);
WpMat4 *wpMat4Copy(WpMat4 *out, const WpMat4 *in);
WpMat4 *wpMat4IdentityColumns(WpMat4 *m);
void wpMat4MulVec(const WpMat4 *m, WpVec4 *out, const WpVec4 *v);
WpMat4 *wpMat4RotateY(WpMat4 *m, float angle);
WpMat4 *wpMat4RotateZ(WpMat4 *m, float angle);
WpMat4 *wpMat4Translate(WpMat4 *m, float x, float y, float z);
WpMat4 *wpMat4Multiply(WpMat4 *out, const WpMat4 *a, const WpMat4 *b);
WpQuat *wpQuatInit(WpQuat *q);
WpQuat *wpQuatSet(WpQuat *q, float x, float y, float z, float w);
WpQuat *wpQuatIdentity(WpQuat *q);
float *wpFloatArrayAtB(float *base, int index);
WpVec4 *wpVec4Normalize4(WpVec4 *v);
WpQuat *wpQuatAxisAngle(WpQuat *out, float angle, float x, float y, float z);
WpQuat *wpQuatAxisAngleVec(WpQuat *out, const float *axis, float angle);
WpQuat *wpQuatMul(WpQuat *out, const WpQuat *a, const WpQuat *b);
WpQuat *wpQuatMulB(WpQuat *out, const WpQuat *a, const WpQuat *b);
int wpQuatToMat4(const WpQuat *q, WpMat4 *out);

short wpDegToFixedAngle(float deg);
short wpRadToFixedAngle(float rad);
float wpFixedAngleToDeg(short angle);
float wpFixedAngleToRad(short angle);
float wpDegToRad(float deg);
short wpAtan2FixedAngle(float x, float y);
short wpFixedAngleDiff(short from, short to);
