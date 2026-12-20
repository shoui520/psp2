#pragma once

#include "surface_psp2.h"

class DepthStencilSurfacePsp2 : public SurfacePsp2 {
	friend class ColorDisplayBuffersPsp2;
	friend int wpCharaGetDisplayEntry(unsigned int **outA, unsigned int *outB,
					  unsigned int *outC, unsigned int **outD);
public:
	DepthStencilSurfacePsp2() { DepthStencilSurfacePsp2::clear(); }
	~DepthStencilSurfacePsp2();

	SurfacePsp2 *clear();
	int initialize(unsigned int format, unsigned short width,
		       unsigned short height, int heapKind, unsigned int align);
	int initializeWithData(unsigned int format, unsigned short width,
			       unsigned short height, void *data);
	int deleteData();
	SurfacePsp2 *release();

private:
	unsigned int m_hasStencil;
	SceGxmDepthStencilSurface m_surface;
	void *m_renderTarget;
	unsigned int m_strideInSamples;
};
