#include "wp_math.h"
#include "sh_heap.h"

extern "C" float _FSin(int mode, float angle);

WpVec4 *wpVec4Init(WpVec4 *v)
{
	v->x = 0.0f;
	v->y = 0.0f;
	v->z = 0.0f;
	v->w = 1.0f;
	return v;
}

WpVec4 *wpVec4Scale(WpVec4 *out, const WpVec4 *v, float s)
{
	out->x = 0.0f;
	out->y = 0.0f;
	out->z = 0.0f;
	out->w = 1.0f;
	out->x = s * v->x;
	out->y = s * v->y;
	out->z = s * v->z;
	return out;
}

WpMat4 *wpMat4Identity(WpMat4 *m)
{
	m->m[0] = 1.0f;
	m->m[1] = 0.0f;
	m->m[2] = 0.0f;
	m->m[3] = 0.0f;
	m->m[4] = 0.0f;
	m->m[5] = 1.0f;
	m->m[6] = 0.0f;
	m->m[7] = 0.0f;
	m->m[8] = 0.0f;
	m->m[9] = 0.0f;
	m->m[10] = 1.0f;
	m->m[11] = 0.0f;
	m->m[12] = 0.0f;
	m->m[13] = 0.0f;
	m->m[14] = 0.0f;
	m->m[15] = 1.0f;
	return m;
}

WpVec4 *wpVec4Set(WpVec4 *v, float x, float y, float z, float w)
{
	v->x = x;
	v->y = y;
	v->z = z;
	v->w = w;
	return v;
}

WpVec4 *wpVec4Copy(WpVec4 *out, const WpVec4 *v)
{
	out->x = v->x;
	out->y = v->y;
	out->z = v->z;
	out->w = v->w;
	return out;
}

float *wpFloatArrayAt(float *base, int index)
{
	return base + index;
}

float wpVec4Normalize(WpVec4 *v)
{
	float len = v->x * v->x;
	len += v->y * v->y;
	len += v->z * v->z;
	len = sqrtf(len);
	if (len != 0.0f) {
		v->x = v->x / len;
		v->y = v->y / len;
		v->z = v->z / len;
	}
	return len;
}

float wpVec4Length(const WpVec4 *v)
{
	float len = v->x * v->x;
	len += v->y * v->y;
	len += v->z * v->z;
	return sqrtf(len);
}

float wpVec4Dot(const WpVec4 *a, const WpVec4 *b)
{
	float dot = a->x * b->x;
	dot += a->y * b->y;
	dot += a->z * b->z;
	return dot;
}

WpVec4 *wpVec4Cross(WpVec4 *out, const WpVec4 *a, const WpVec4 *b)
{
	out->x = 0.0f;
	out->y = 0.0f;
	out->z = 0.0f;
	out->w = 1.0f;
	out->x = a->y * b->z - a->z * b->y;
	out->y = a->z * b->x - a->x * b->z;
	out->z = a->x * b->y - a->y * b->x;
	return out;
}

WpVec4 *wpVec4Mul(WpVec4 *out, const WpVec4 *v, float s)
{
	out->x = 0.0f;
	out->y = 0.0f;
	out->z = 0.0f;
	out->w = 1.0f;
	out->x = v->x * s;
	out->y = v->y * s;
	out->z = v->z * s;
	return out;
}

WpVec4 *wpVec4Add(WpVec4 *out, const WpVec4 *a, const WpVec4 *b)
{
	out->x = 0.0f;
	out->y = 0.0f;
	out->z = 0.0f;
	out->w = 1.0f;
	out->x = a->x + b->x;
	out->y = a->y + b->y;
	out->z = a->z + b->z;
	return out;
}

WpVec4 *wpVec4Sub(WpVec4 *out, const WpVec4 *a, const WpVec4 *b)
{
	out->x = 0.0f;
	out->y = 0.0f;
	out->z = 0.0f;
	out->w = 1.0f;
	out->x = a->x - b->x;
	out->y = a->y - b->y;
	out->z = a->z - b->z;
	return out;
}

WpVec4 *wpVec4AddTo(WpVec4 *a, const WpVec4 *b)
{
	a->x = a->x + b->x;
	a->y = a->y + b->y;
	a->z = a->z + b->z;
	return a;
}

WpVec4 *wpVec4ScaleTo(WpVec4 *v, float s)
{
	v->x = v->x * s;
	v->y = v->y * s;
	v->z = v->z * s;
	return v;
}

WpMat4 *wpMat4Copy(WpMat4 *out, const WpMat4 *in)
{
	*out = *in;
	return out;
}

WpMat4 *wpMat4IdentityColumns(WpMat4 *m)
{
	m->m[0] = 1.0f;
	m->m[4] = 0.0f;
	m->m[8] = 0.0f;
	m->m[12] = 0.0f;
	m->m[1] = 0.0f;
	m->m[5] = 1.0f;
	m->m[9] = 0.0f;
	m->m[13] = 0.0f;
	m->m[2] = 0.0f;
	m->m[6] = 0.0f;
	m->m[10] = 1.0f;
	m->m[14] = 0.0f;
	m->m[3] = 0.0f;
	m->m[7] = 0.0f;
	m->m[11] = 0.0f;
	m->m[15] = 1.0f;
	return m;
}

void wpMat4MulVec(const WpMat4 *m, WpVec4 *out, const WpVec4 *v)
{
	float vx = v->x;
	float vy = v->y;
	float vz = v->z;
	float vw = v->w;
	float *o = &out->x;
	for (int i = 0; i < 4; i++) {
		float sum = m->m[i] * vx;
		sum += m->m[i + 4] * vy;
		sum += m->m[i + 8] * vz;
		sum += m->m[i + 12] * vw;
		o[i] = sum;
	}
}

WpMat4 *wpMat4RotateY(WpMat4 *m, float angle)
{
	float rot[16];
	rot[1] = 0.0f;
	rot[3] = 0.0f;
	rot[4] = 0.0f;
	rot[5] = 1.0f;
	rot[6] = 0.0f;
	rot[7] = 0.0f;
	rot[9] = 0.0f;
	rot[11] = 0.0f;
	rot[12] = 0.0f;
	rot[13] = 0.0f;
	rot[14] = 0.0f;
	rot[15] = 1.0f;
	float c = _FSin(1, angle);
	rot[0] = c;
	float s = _FSin(0, angle);
	rot[8] = s;
	rot[10] = c;
	rot[2] = -s;
	WpMat4 tmp;
	tmp.m[0] = 1.0f;
	tmp.m[1] = 0.0f;
	tmp.m[2] = 0.0f;
	tmp.m[3] = 0.0f;
	tmp.m[4] = 0.0f;
	tmp.m[5] = 1.0f;
	tmp.m[6] = 0.0f;
	tmp.m[7] = 0.0f;
	tmp.m[8] = 0.0f;
	tmp.m[9] = 0.0f;
	tmp.m[10] = 1.0f;
	tmp.m[11] = 0.0f;
	tmp.m[12] = 0.0f;
	tmp.m[13] = 0.0f;
	tmp.m[14] = 0.0f;
	tmp.m[15] = 1.0f;
	float *dst = tmp.m;
	for (int i = 0; i < 4; i++) {
		const float *src = rot;
		float *d = dst;
		for (int j = 0; j < 4; j++) {
			float sum = 0.0f;
			sum += m->m[i] * src[0];
			sum += m->m[i + 4] * src[1];
			sum += m->m[i + 8] * src[2];
			sum += m->m[i + 12] * src[3];
			*d = sum;
			d += 4;
			src += 4;
		}
		dst++;
	}
	*m = tmp;
	return m;
}

WpMat4 *wpMat4RotateZ(WpMat4 *m, float angle)
{
	float rot[16];
	rot[2] = 0.0f;
	rot[3] = 0.0f;
	rot[6] = 0.0f;
	rot[7] = 0.0f;
	rot[8] = 0.0f;
	rot[9] = 0.0f;
	rot[10] = 1.0f;
	rot[11] = 0.0f;
	rot[12] = 0.0f;
	rot[13] = 0.0f;
	rot[14] = 0.0f;
	rot[15] = 1.0f;
	float c = _FSin(1, angle);
	rot[0] = c;
	float s = -_FSin(0, angle);
	rot[5] = c;
	WpMat4 tmp;
	tmp.m[0] = 1.0f;
	tmp.m[1] = 0.0f;
	tmp.m[2] = 0.0f;
	tmp.m[3] = 0.0f;
	tmp.m[4] = 0.0f;
	tmp.m[5] = 1.0f;
	tmp.m[6] = 0.0f;
	tmp.m[7] = 0.0f;
	tmp.m[8] = 0.0f;
	tmp.m[9] = 0.0f;
	tmp.m[10] = 1.0f;
	tmp.m[11] = 0.0f;
	tmp.m[12] = 0.0f;
	tmp.m[13] = 0.0f;
	tmp.m[14] = 0.0f;
	tmp.m[15] = 1.0f;
	rot[4] = s;
	rot[1] = -s;
	float *dst = tmp.m;
	for (int i = 0; i < 4; i++) {
		const float *src = rot;
		float *d = dst;
		for (int j = 0; j < 4; j++) {
			float sum = 0.0f;
			sum += m->m[i] * src[0];
			sum += m->m[i + 4] * src[1];
			sum += m->m[i + 8] * src[2];
			sum += m->m[i + 12] * src[3];
			*d = sum;
			d += 4;
			src += 4;
		}
		dst++;
	}
	*m = tmp;
	return m;
}

WpMat4 *wpMat4Translate(WpMat4 *m, float x, float y, float z)
{
	float trans[16];
	trans[0] = 1.0f;
	trans[1] = 0.0f;
	trans[2] = 0.0f;
	trans[12] = x;
	trans[3] = 0.0f;
	trans[13] = y;
	trans[4] = 0.0f;
	trans[14] = z;
	trans[5] = 1.0f;
	trans[6] = 0.0f;
	trans[7] = 0.0f;
	trans[8] = 0.0f;
	trans[9] = 0.0f;
	trans[10] = 1.0f;
	trans[11] = 0.0f;
	trans[15] = 1.0f;
	WpMat4 tmp;
	tmp.m[0] = 1.0f;
	tmp.m[1] = 0.0f;
	tmp.m[2] = 0.0f;
	tmp.m[3] = 0.0f;
	tmp.m[4] = 0.0f;
	tmp.m[5] = 1.0f;
	tmp.m[6] = 0.0f;
	tmp.m[7] = 0.0f;
	tmp.m[8] = 0.0f;
	tmp.m[9] = 0.0f;
	tmp.m[10] = 1.0f;
	tmp.m[11] = 0.0f;
	tmp.m[12] = 0.0f;
	tmp.m[13] = 0.0f;
	tmp.m[14] = 0.0f;
	tmp.m[15] = 1.0f;
	float *dst = tmp.m;
	for (int i = 0; i < 4; i++) {
		const float *src = trans;
		float *d = dst;
		for (int j = 0; j < 4; j++) {
			float sum = 0.0f;
			sum += m->m[i] * src[0];
			sum += m->m[i + 4] * src[1];
			sum += m->m[i + 8] * src[2];
			sum += m->m[i + 12] * src[3];
			*d = sum;
			d += 4;
			src += 4;
		}
		dst++;
	}
	*m = tmp;
	return m;
}

WpMat4 *wpMat4Multiply(WpMat4 *out, const WpMat4 *a, const WpMat4 *b)
{
	*out = *a;
	WpMat4 tmp;
	tmp.m[0] = 1.0f;
	tmp.m[1] = 0.0f;
	tmp.m[2] = 0.0f;
	tmp.m[3] = 0.0f;
	tmp.m[4] = 0.0f;
	tmp.m[5] = 1.0f;
	tmp.m[6] = 0.0f;
	tmp.m[7] = 0.0f;
	tmp.m[8] = 0.0f;
	tmp.m[9] = 0.0f;
	tmp.m[10] = 1.0f;
	tmp.m[11] = 0.0f;
	tmp.m[12] = 0.0f;
	tmp.m[13] = 0.0f;
	tmp.m[14] = 0.0f;
	tmp.m[15] = 1.0f;
	float *dst = tmp.m;
	for (int i = 0; i < 4; i++) {
		const float *src = b->m;
		float *d = dst;
		for (int j = 0; j < 4; j++) {
			float sum = 0.0f;
			sum += out->m[i] * src[0];
			sum += out->m[i + 4] * src[1];
			sum += out->m[i + 8] * src[2];
			sum += out->m[i + 12] * src[3];
			*d = sum;
			d += 4;
			src += 4;
		}
		dst++;
	}
	*out = tmp;
	return out;
}

WpQuat *wpQuatInit(WpQuat *v)
{
	v->x = 0.0f;
	v->y = 0.0f;
	v->z = 0.0f;
	v->w = 1.0f;
	return v;
}

WpQuat *wpQuatSet(WpQuat *v, float x, float y, float z, float w)
{
	v->x = x;
	v->y = y;
	v->z = z;
	v->w = w;
	return v;
}

WpQuat *wpQuatIdentity(WpQuat *v)
{
	v->x = 0.0f;
	v->y = 0.0f;
	v->z = 0.0f;
	v->w = 1.0f;
	return v;
}

float *wpFloatArrayAtB(float *base, int index)
{
	return base + index;
}

WpVec4 *wpVec4Normalize4(WpVec4 *v)
{
	float len = v->x * v->x;
	len += v->y * v->y;
	len += v->z * v->z;
	len += v->w * v->w;
	len = sqrtf(len);
	v->x = v->x / len;
	v->y = v->y / len;
	v->z = v->z / len;
	v->w = v->w / len;
	return v;
}

WpQuat *wpQuatAxisAngle(WpQuat *out, float angle, float x, float y, float z)
{
	float half = angle * 0.5f;
	float s = _FSin(0, half);
	out->x = x * s;
	out->y = y * s;
	out->z = z * s;
	out->w = _FSin(1, half);
	return out;
}

WpQuat *wpQuatAxisAngleVec(WpQuat *out, const float *axis, float angle)
{
	float half = angle * 0.5f;
	float s = _FSin(0, half);
	out->x = s * axis[0];
	out->y = s * axis[1];
	out->z = s * axis[2];
	out->w = _FSin(1, half);
	return out;
}

WpQuat *wpQuatMul(WpQuat *out, const WpQuat *a, const WpQuat *b)
{
	float x = a->w * b->x;
	x += a->x * b->w;
	x += a->y * b->z;
	x -= a->z * b->y;
	float y = a->w * b->y;
	y -= a->x * b->z;
	y += a->y * b->w;
	y += a->z * b->x;
	float z = a->w * b->z;
	z += a->x * b->y;
	z -= a->y * b->x;
	z += a->z * b->w;
	float w = a->x * b->x;
	w = a->w * b->w - w;
	w -= a->y * b->y;
	w -= a->z * b->z;
	out->x = x;
	out->y = y;
	out->z = z;
	out->w = w;
	return out;
}

WpQuat *wpQuatMulB(WpQuat *out, const WpQuat *a, const WpQuat *b)
{
	return wpQuatMul(out, a, b);
}

int wpQuatToMat4(const WpQuat *q, WpMat4 *out)
{
	float x = q->x;
	float y = q->y;
	float z = q->z;
	float w = q->w;
	float xx = x * x * 2.0f;
	float yy = y * y * 2.0f;
	float zz = z * z * 2.0f;
	float xy = x * y * 2.0f;
	float yz = y * z * 2.0f;
	float zx = x * z * 2.0f;
	float yw = w * y * 2.0f;
	float xw = w * x * 2.0f;
	float zw = w * z * 2.0f;
	out->m[0] = 1.0f - yy - zz;
	out->m[1] = xy + zw;
	out->m[2] = zx - yw;
	out->m[3] = 0.0f;
	out->m[4] = xy - zw;
	out->m[5] = 1.0f - zz - xx;
	out->m[6] = yz + xw;
	out->m[7] = 0.0f;
	out->m[8] = zx + yw;
	out->m[9] = yz - xw;
	out->m[10] = 1.0f - xx - yy;
	out->m[11] = 0.0f;
	out->m[12] = 0.0f;
	out->m[13] = 0.0f;
	out->m[14] = 0.0f;
	out->m[15] = 1.0f;
	return 0;
}

static const float WP_PI = 3.1415927f;

short wpDegToFixedAngle(float deg)
{
	return static_cast<short>(static_cast<int>((deg * 32768.0f) / 180.0f));
}

short wpRadToFixedAngle(float rad)
{
	return static_cast<short>(static_cast<int>((rad * 32768.0f) / WP_PI));
}

float wpFixedAngleToDeg(short angle)
{
	return (static_cast<float>(angle) * 180.0f) / 32768.0f;
}

float wpFixedAngleToRad(short angle)
{
	return (static_cast<float>(angle) * WP_PI) / 32768.0f;
}

float wpDegToRad(float deg)
{
	return (deg * WP_PI) / 180.0f;
}

short wpAtan2FixedAngle(float x, float y)
{
	if (x > 0.0f)
		return wpRadToFixedAngle(atanf(y / x));
	if (x < 0.0f)
		return wpRadToFixedAngle(atanf(y / x) + WP_PI);
	return (y > 0.0f) ? static_cast<short>(0x4000) : static_cast<short>(-0x4000);
}

short wpFixedAngleDiff(short from, short to)
{
	int diff = static_cast<int>(to) - static_cast<int>(from);
	if (diff >= 0x8000)
		return static_cast<short>(diff - 0x10000);
	if (diff < -0x8000)
		return static_cast<short>(diff + 0x10000);
	return static_cast<short>(diff);
}
