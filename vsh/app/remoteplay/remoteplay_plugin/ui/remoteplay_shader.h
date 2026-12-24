/* What the session's video is drawn with when it is not the size of its screen. */
#ifndef REMOTEPLAY_UI_REMOTEPLAY_SHADER_H
#define REMOTEPLAY_UI_REMOTEPLAY_SHADER_H

#include <graphics/drawobj/plane_obj.h>

template<class Fragment>
struct ScreenProgram;

class ResizeFragShader;
class LinearFragShader;
class LanczosFragShader;

class ScreenShader : public paf::graph::Shader {
public:
	enum Filter {
		FILTER_NONE,
		FILTER_LINEAR,
		FILTER_LANCZOS
	};

	ScreenShader(int filter);

	virtual ~ScreenShader();
	virtual int32_t Draw(paf::graph::PlaneObjDrawParams &params);

private:
	ScreenProgram<ResizeFragShader> *m_resize;
	ScreenProgram<LinearFragShader> *m_linear;
	ScreenProgram<LanczosFragShader> *m_lanczos;
	int m_filter;
};

#endif /* REMOTEPLAY_UI_REMOTEPLAY_SHADER_H */
