/*
 * ePSP MIPS 3D Dolphin lighting test (light.prx) - directional light mesh
 * Reconstructed from SceCompatDiagTest embedded ePSP DATA.PSP (module "light" v1.1).
 */

#define _DIRECTION_C_
#include <stdio.h>
#include <psptypes.h>
#include <libgu.h>
#include <libgum.h>
#include "main.h"

static const float s_direct_t[28 * 3] = {
	 0.002485f,  0.000000f, -0.011773f,
	-0.094464f,  0.000000f, -0.002078f,
	-0.075074f,  0.000000f,  1.111557f,
	-0.075074f,  0.000000f,  1.538938f,
	-0.434547f,  0.000000f,  1.150174f,
	-0.133244f,  0.000000f,  1.917515f,
	-0.007210f,  0.000000f,  1.985379f,
	 0.002485f,  0.000705f, -0.011773f,
	-0.094464f, -0.064321f, -0.002078f,
	-0.075074f, -0.058822f,  1.111557f,
	-0.121262f, -0.077662f,  1.490409f,
	-0.208499f, -0.089290f,  1.611513f,
	-0.133244f, -0.110808f,  1.917515f,
	-0.007210f, -0.002654f,  1.985379f,
	-0.002485f,  0.000705f, -0.011773f,
	 0.094464f, -0.064321f, -0.002078f,
	 0.075074f, -0.058822f,  1.111557f,
	 0.121262f, -0.077662f,  1.490409f,
	 0.208499f, -0.089290f,  1.611513f,
	 0.133244f, -0.110808f,  1.917515f,
	 0.007210f, -0.002654f,  1.985379f,
	-0.002485f,  0.000000f, -0.011773f,
	 0.094464f,  0.000000f, -0.002078f,
	 0.075074f,  0.000000f,  1.111557f,
	 0.075074f,  0.000000f,  1.538938f,
	 0.434547f,  0.000000f,  1.150174f,
	 0.133244f,  0.000000f,  1.917515f,
	 0.007210f,  0.000000f,  1.985379f,
};

static const float s_direct_b[28 * 3] = {
	-0.007210f,  0.000000f,  1.985379f,
	-0.133244f,  0.000000f,  1.917515f,
	-0.434547f,  0.000000f,  1.150174f,
	-0.075074f,  0.000000f,  1.538938f,
	-0.075074f,  0.000000f,  1.111557f,
	-0.094464f,  0.000000f, -0.002078f,
	 0.002485f,  0.000000f, -0.011773f,
	-0.007210f,  0.002654f,  1.985379f,
	-0.133244f,  0.110808f,  1.917515f,
	-0.208499f,  0.089290f,  1.611513f,
	-0.121262f,  0.077662f,  1.490409f,
	-0.075074f,  0.058822f,  1.111557f,
	-0.094464f,  0.064321f, -0.002078f,
	 0.002485f, -0.000705f, -0.011773f,
	 0.007210f,  0.002654f,  1.985379f,
	 0.133244f,  0.110808f,  1.917515f,
	 0.208499f,  0.089290f,  1.611513f,
	 0.121262f,  0.077662f,  1.490409f,
	 0.075074f,  0.058822f,  1.111557f,
	 0.094464f,  0.064321f, -0.002078f,
	-0.002485f, -0.000705f, -0.011773f,
	 0.007210f,  0.000000f,  1.985379f,
	 0.133244f,  0.000000f,  1.917515f,
	 0.434547f,  0.000000f,  1.150174f,
	 0.075074f,  0.000000f,  1.538938f,
	 0.075074f,  0.000000f,  1.111557f,
	 0.094464f,  0.000000f, -0.002078f,
	-0.002485f,  0.000000f, -0.011773f,
};

static inline void draw_part_direct(const float *p)
{
	sceGumDrawSpline(SCEGU_VERTEX_FLOAT, 7, 4,
		SCEGU_OPEN_OPEN, SCEGU_OPEN_OPEN, NULL, p);
}

void drawDirection(unsigned int diffuse, unsigned int ambient,
	const ScePspFVector3 *vec)
{
	static const ScePspFVector3 trans[3] = {
		{ 0.766038f, -0.141695f, -1.362407f},
		{-0.762509f, -0.141695f, -1.251208f},
		{ 0.000000f,  0.203686f, -0.854068f},
	};
	static const ScePspFVector3 scale = {2.500000f, 2.500000f, 2.500000f};
	int i;

	sceGumPushMatrix();
	sceGumScale(&scale);
	if (vec != NULL) {
		sceGumScale(vec);
	}
	sceGumRotateY(SCEGU_RAD(180.0f));
	sceGuMaterial(SCEGU_DIFFUSE, diffuse);
	sceGuMaterial(SCEGU_AMBIENT, ambient);
	sceGuPatchPrim(SCEGU_PRIM_TRIANGLE_STRIP);
	for (i = 0; i < 3; i++) {
		sceGumPushMatrix();
		sceGumTranslate(&trans[i]);
		draw_part_direct(s_direct_t);
		draw_part_direct(s_direct_b);
		sceGumPopMatrix();
	}
	sceGumPopMatrix();
}
