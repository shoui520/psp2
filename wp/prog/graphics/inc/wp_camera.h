#pragma once

#include "wp_math.h"

// Camera and projection matrix stack used by the Welcome Park renderer.
// The camera keeps a stack of model/view matrices (16 levels) and a small
// set of inline projection matrices, plus the cached projection * view result.
class WpCamera {
public:
	WpCamera();
	virtual ~WpCamera();

	WpMat4 *setup(float viewWidth, float viewHeight, float screenWidth,
		      float screenHeight, float depthMin, float depthMax);
	virtual int setPerspective(float left, float right, float bottom, float top,
				   float nearZ, float farZ, float fovScale);
	virtual int setOrthographic(float scale, float nearZ, float farZ);
	virtual int setFov(float fovDegrees, float nearZ, float farZ);
	virtual int lookAt(float eyeX, float eyeY, float eyeZ,
			   float targetX, float targetY, float targetZ, float rollDegrees);
	virtual void popMatrix();
	virtual void popProjection();

	void pushMatrix();
	WpMat4 *getProjectionMatrix();
	void getViewMatrix(WpMat4 *out);
	WpMat4 *getViewMatrixPtr();
	void setViewMatrix(const WpMat4 *matrix);
	WpMat4 *getModelMatrix();
	WpMat4 *getViewProjectionMatrix();
	const WpVec4 &getEye() const { return m_eye; }
	float getScreenWidth() const { return m_screenWidth; }
	float getScreenHeight() const { return m_screenHeight; }
	float getOrthoScale() const { return m_orthoScale; }
	float getFovScale() const { return m_fovScale; }

private:
	void buildViewMatrix(WpMat4 *out, float eyeX, float eyeY, float eyeZ,
			     float targetX, float targetY, float targetZ, float rollDegrees);

	float m_viewWidth;
	float m_viewHeight;
	float m_screenWidth;
	float m_screenHeight;
	float m_viewRatioX;
	float m_viewRatioY;
	float m_fitScaleX;
	float m_fitScaleY;
	float m_near;
	float m_far;
	float m_depthMin;
	float m_depthMax;
	float m_fov;
	float m_fovScale;
	float m_left;
	float m_right;
	float m_bottom;
	float m_top;
	float m_orthoScale;
	WpVec4 m_eye;
	WpVec4 m_target;
	int m_matrixCount;
	int m_matrixDepth;
	int m_projectionIndex;
	bool m_matrixDirty;
	bool m_viewDirty;
	bool m_projectionDirty;
	WpMat4 *m_modelMatrices;
	WpMat4 *m_viewMatrices;
	WpMat4 m_matrices[5];
};
