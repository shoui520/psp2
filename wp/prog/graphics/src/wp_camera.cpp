#include "wp_camera.h"

#include <math.h>
#include <stddef.h>

#include "sh_heap.h"

extern "C" float _FSin(int mode, float angle);

WpCamera::WpCamera()
{
	wpVec4Init(&m_eye);
	wpVec4Init(&m_target);
	wpMat4Identity(&m_matrices[0]);
	wpMat4Identity(&m_matrices[1]);
	wpMat4Identity(&m_matrices[2]);
	wpMat4Identity(&m_matrices[3]);
	wpMat4Identity(&m_matrices[4]);

	float screenHeight = m_screenHeight;
	m_viewWidth = 4.0f;
	m_viewHeight = 3.0f;
	m_screenWidth = 480.0f;
	m_viewRatioX = m_viewWidth / m_screenWidth;
	m_viewRatioY = m_viewHeight / screenHeight;
	float fitScaleX;
	float fitScaleY;
	if (m_viewRatioX > m_viewRatioY) {
		fitScaleY = 1.0f;
		fitScaleX = m_viewRatioY / m_viewRatioX;
	} else {
		fitScaleY = 1.0f;
		if (m_viewRatioX < m_viewRatioY)
			fitScaleY = m_viewRatioX / m_viewRatioY;
		fitScaleX = 1.0f;
	}
	m_fitScaleX = fitScaleX;
	m_fitScaleY = fitScaleY;
	m_near = 0.1f;
	m_far = 32768.0f;
	m_depthMin = 1.0f;
	m_depthMax = -1.0f;
	m_fov = 45.0f;
	m_fovScale = ((screenHeight * fitScaleY) * 0.5f) /
		     tanf(((m_fov * 0.5f) * 3.1415927f) / 180.0f);
	m_matrixDirty = false;
	m_viewDirty = false;
	m_projectionDirty = false;
	m_left = m_screenWidth * -0.5f;
	m_right = -(m_screenWidth * -0.5f);
	m_bottom = m_screenHeight * -0.5f;
	m_top = -(m_screenHeight * -0.5f);
	wpMat4IdentityColumns(&m_matrices[3]);
	wpMat4IdentityColumns(&m_matrices[2]);
	wpMat4IdentityColumns(&m_matrices[4]);
	m_matrixCount = 0;
	m_matrixDepth = 0;
	m_modelMatrices = NULL;
	m_viewMatrices = NULL;
	m_projectionIndex = 0;
	m_orthoScale = 1.0f;
}

WpCamera::~WpCamera()
{
	delete[] m_viewMatrices;
	m_viewMatrices = NULL;
	delete[] m_modelMatrices;
	m_modelMatrices = NULL;
}

WpMat4 *WpCamera::setup(float viewWidth, float viewHeight, float screenWidth,
		       float screenHeight, float depthMin, float depthMax)
{
	m_matrixCount = 16;
	m_matrixDepth = 0;
	ShHeap *heap = &g_wpHeaps[4].mHeap;
	WpMat4 *modelMatrices = (WpMat4 *)heap->allocate(0x400, false);
	WpMat4 *result = NULL;
	if (modelMatrices != NULL) {
		WpMat4 *matrix = modelMatrices;
		for (int i = 0; i < 4; i++) {
			wpMat4Identity(&matrix[0]);
			wpMat4Identity(&matrix[1]);
			wpMat4Identity(&matrix[2]);
			wpMat4Identity(&matrix[3]);
			matrix += 4;
		}
		result = modelMatrices;
	}
	int count = m_matrixCount;
	m_modelMatrices = result;
	WpMat4 *viewMatrices = (WpMat4 *)heap->allocate((unsigned int)count << 6, false);
	result = NULL;
	if (viewMatrices != NULL) {
		for (int i = 0; i < count; i++)
			wpMat4Identity(&viewMatrices[i]);
		result = viewMatrices;
	}
	m_viewMatrices = result;
	m_viewWidth = viewWidth;
	m_viewHeight = viewHeight;
	m_screenWidth = screenWidth;
	m_screenHeight = screenHeight;
	m_viewRatioX = m_viewWidth / m_screenWidth;
	m_viewRatioY = m_viewHeight / m_screenHeight;
	float fitScaleX;
	float fitScaleY;
	if (m_viewRatioX > m_viewRatioY) {
		fitScaleY = 1.0f;
		fitScaleX = m_viewRatioY / m_viewRatioX;
	} else {
		fitScaleY = 1.0f;
		if (m_viewRatioX < m_viewRatioY)
			fitScaleY = m_viewRatioX / m_viewRatioY;
		fitScaleX = 1.0f;
	}
	m_fitScaleX = fitScaleX;
	m_fitScaleY = fitScaleY;
	m_depthMin = depthMin;
	m_depthMax = depthMax;
	return result;
}

int WpCamera::setPerspective(float left, float right, float bottom, float top,
			    float nearZ, float farZ, float fovScale)
{
	m_near = nearZ;
	m_far = farZ;
	m_fovScale = fovScale;
	m_left = left;
	m_right = right;
	m_bottom = bottom;
	m_top = top;
	float width = right - left;
	float height = bottom - top;
	float projectionXScale = (fovScale * 2.0f) / width;
	float projectionXOffset = (left + right) / width;
	float projectionYScale = (fovScale * 2.0f) / height;
	float projectionYOffset = (top + bottom) / height;
	float depthScale = -(farZ + nearZ) / (farZ - nearZ);
	float depthOffset = -((nearZ * 2.0f) * farZ) / (farZ - nearZ);
	WpMat4 *matrix = &m_matrices[m_projectionIndex];
	wpMat4IdentityColumns(matrix);
	matrix->m[0] = projectionXScale;
	matrix->m[8] = projectionXOffset;
	matrix->m[5] = projectionYScale;
	matrix->m[9] = projectionYOffset;
	matrix->m[10] = depthScale;
	matrix->m[14] = depthOffset;
	matrix->m[11] = -1.0f;
	matrix->m[15] = 0.0f;
	m_matrixDirty = true;
	m_projectionDirty = true;
	return 1;
}

int WpCamera::setOrthographic(float scale, float nearZ, float farZ)
{
	float halfWidth = m_screenWidth * 0.5f;
	float negHalfWidth = -(m_screenWidth * 0.5f);
	float halfHeight = m_screenHeight * 0.5f;
	float negHalfHeight = -(m_screenHeight * 0.5f);
	m_near = nearZ;
	m_far = farZ;
	m_orthoScale = scale;
	WpMat4 *matrix = &m_matrices[m_projectionIndex];
	wpMat4IdentityColumns(matrix);
	matrix->m[10] = -2.0f / (farZ - nearZ);
	matrix->m[0] = (2.0f / (halfWidth - negHalfWidth)) * scale;
	matrix->m[12] = -(negHalfWidth + halfWidth) / (halfWidth - negHalfWidth);
	matrix->m[5] = (2.0f / (halfHeight - negHalfHeight)) * scale;
	matrix->m[13] = -(negHalfHeight + halfHeight) / (halfHeight - negHalfHeight);
	matrix->m[14] = -(farZ + nearZ) / (farZ - nearZ);
	matrix->m[15] = 1.0f;
	m_matrixDirty = true;
	m_projectionDirty = true;
	return 1;
}

int WpCamera::setFov(float fovDegrees, float nearZ, float farZ)
{
	float aspect = m_screenHeight * m_fitScaleY;
	float halfHeight = aspect * 0.5f;
	m_fov = fovDegrees;
	float angle = ((fovDegrees * 0.5f) * 3.1415927f) / 180.0f;
	float fovScale = halfHeight / tanf(angle);
	float halfWidth = m_screenWidth * 0.5f;
	float screenHeight = m_screenHeight * 0.5f;
	return setPerspective(-halfWidth, halfWidth, screenHeight, -screenHeight,
			      nearZ, farZ, fovScale);
}

int WpCamera::lookAt(float eyeX, float eyeY, float eyeZ,
		     float targetX, float targetY, float targetZ, float rollDegrees)
{
	buildViewMatrix(&m_viewMatrices[m_matrixDepth], eyeX, eyeY, eyeZ,
			targetX, targetY, targetZ, rollDegrees);
	m_matrixDirty = true;
	m_viewDirty = true;
	m_projectionDirty = true;
	return 1;
}

void WpCamera::popMatrix()
{
	int depth = m_matrixDepth - 1;
	m_matrixDirty = true;
	m_viewDirty = true;
	m_projectionDirty = true;
	m_matrixDepth = depth;
}

void WpCamera::popProjection()
{
	int index = m_projectionIndex - 1;
	m_matrixDirty = true;
	m_projectionDirty = true;
	m_projectionIndex = index;
}

void WpCamera::pushMatrix()
{
	WpMat4 *model = &m_modelMatrices[m_matrixDepth];
	model[1] = model[0];
	WpMat4 *view = &m_viewMatrices[m_matrixDepth];
	view[1] = view[0];
	m_matrixDepth++;
}

WpMat4 *WpCamera::getProjectionMatrix()
{
	return &m_matrices[m_projectionIndex];
}

void WpCamera::getViewMatrix(WpMat4 *out)
{
	const WpMat4 *view = &m_viewMatrices[m_matrixDepth];
	for (int i = 0; i < 16; i++)
		out->m[i] = view->m[i];
}

WpMat4 *WpCamera::getViewMatrixPtr()
{
	return &m_viewMatrices[m_matrixDepth];
}

void WpCamera::setViewMatrix(const WpMat4 *matrix)
{
	WpMat4 *view = &m_viewMatrices[m_matrixDepth];
	for (int i = 0; i < 16; i++)
		view->m[i] = matrix->m[i];
	m_matrixDirty = true;
	m_viewDirty = true;
	m_projectionDirty = true;
}

WpMat4 *WpCamera::getModelMatrix()
{
	return &m_modelMatrices[m_matrixDepth];
}

WpMat4 *WpCamera::getViewProjectionMatrix()
{
	if (!m_matrixDirty)
		return &m_matrices[2];
	WpMat4 result;
	wpMat4Multiply(&result, &m_matrices[m_projectionIndex],
		       &m_viewMatrices[m_matrixDepth]);
	m_matrices[2] = result;
	m_matrixDirty = false;
	return &m_matrices[2];
}

void WpCamera::buildViewMatrix(WpMat4 *out, float eyeX, float eyeY, float eyeZ,
			       float targetX, float targetY, float targetZ,
			       float rollDegrees)
{
	float eyeXValue = eyeX;
	float eyeYValue = eyeY;
	WpVec4 direction;
	WpVec4 tmpVector;
	WpMat4 tmpResult;
	WpMat4 tmpMatrix;

	wpVec4Init(&direction);
	wpVec4Init(&tmpVector);
	wpMat4Identity(&tmpMatrix);
	float *dir = &direction.x;
	*wpFloatArrayAt(dir, 0) = targetX - eyeX;
	*wpFloatArrayAt(dir, 1) = targetY - eyeY;
	*wpFloatArrayAt(dir, 2) = targetZ - eyeZ;
	float dx0 = *wpFloatArrayAt(dir, 0);
	float dx1 = *wpFloatArrayAt(dir, 0);
	float dy0 = *wpFloatArrayAt(dir, 1);
	float dot0 = dy0 * *wpFloatArrayAt(dir, 1) + dx0 * dx1;
	float dz0 = *wpFloatArrayAt(dir, 2);
	float dotAll = dot0 + dz0 * *wpFloatArrayAt(dir, 2);
	float lengthAll = sqrtf(dotAll);
	float dx2 = *wpFloatArrayAt(dir, 0);
	float dx3 = *wpFloatArrayAt(dir, 0);
	float dz2 = *wpFloatArrayAt(dir, 2);
	float dotXZ = dz2 * *wpFloatArrayAt(dir, 2) + dx2 * dx3;
	float lengthXZ = sqrtf(dotXZ);
	wpMat4IdentityColumns(out);
	if (lengthXZ != 0.0f) {
		float negDz = -*wpFloatArrayAt(dir, 2);
		out->m[4] = 0.0f;
		out->m[0] = negDz / lengthXZ;
		float dx4 = *wpFloatArrayAt(dir, 0);
		float zScale = out->m[0];
		out->m[12] = 0.0f;
		out->m[1] = 0.0f;
		float xScale = dx4 / lengthXZ;
		out->m[10] = zScale;
		out->m[5] = 1.0f;
		out->m[8] = xScale;
		out->m[9] = 0.0f;
		out->m[13] = 0.0f;
		out->m[6] = 0.0f;
		out->m[2] = -xScale;
		out->m[14] = 0.0f;
		out->m[3] = 0.0f;
		out->m[7] = 0.0f;
		out->m[11] = 0.0f;
		out->m[15] = 1.0f;
	}
	tmpMatrix.m[0] = 1.0f;
	tmpMatrix.m[4] = 0.0f;
	tmpMatrix.m[8] = 0.0f;
	tmpMatrix.m[12] = 0.0f;
	tmpMatrix.m[5] = lengthXZ / lengthAll;
	tmpMatrix.m[1] = 0.0f;
	float dirY = *wpFloatArrayAt(dir, 1);
	tmpMatrix.m[13] = 0.0f;
	tmpMatrix.m[2] = 0.0f;
	tmpMatrix.m[10] = tmpMatrix.m[5];
	tmpMatrix.m[14] = 0.0f;
	tmpMatrix.m[9] = dirY / lengthAll;
	tmpMatrix.m[3] = 0.0f;
	tmpMatrix.m[7] = 0.0f;
	tmpMatrix.m[11] = 0.0f;
	tmpMatrix.m[6] = -(dirY / lengthAll);
	tmpMatrix.m[15] = 1.0f;
	wpMat4Multiply(&tmpResult, &tmpMatrix, out);
	*out = tmpResult;
	float negatedRoll = -rollDegrees;
	float radians = (negatedRoll * 3.1415927f) / 180.0f;
	float cosine = _FSin(1, radians);
	float sine = _FSin(0, radians);
	tmpMatrix.m[0] = cosine;
	tmpMatrix.m[4] = -sine;
	tmpMatrix.m[5] = cosine;
	tmpMatrix.m[2] = 0.0f;
	tmpMatrix.m[6] = 0.0f;
	tmpMatrix.m[1] = sine;
	tmpMatrix.m[8] = 0.0f;
	tmpMatrix.m[9] = 0.0f;
	tmpMatrix.m[10] = 1.0f;
	wpMat4Multiply(&tmpResult, &tmpMatrix, out);
	*out = tmpResult;
	out->m[14] = 0.0f;
	out->m[13] = 0.0f;
	out->m[12] = 0.0f;
	*wpFloatArrayAt(dir, 0) = -eyeXValue;
	*wpFloatArrayAt(dir, 1) = -eyeYValue;
	*wpFloatArrayAt(dir, 2) = -eyeZ;
	wpMat4MulVec(out, &tmpVector, &direction);
	out->m[12] = *wpFloatArrayAt(&tmpVector.x, 0);
	out->m[13] = *wpFloatArrayAt(&tmpVector.x, 1);
	out->m[14] = *wpFloatArrayAt(&tmpVector.x, 2);
	m_eye.x = eyeXValue;
	m_eye.y = eyeYValue;
	m_eye.z = eyeZ;
	m_target.x = targetX;
	m_target.y = targetY;
	m_target.z = targetZ;
}
