/*
 * ePSP MIPS 3D Dolphin lighting test (light.prx) - shared declarations
 * Reconstructed from SceCompatDiagTest embedded ePSP DATA.PSP (module "light" v1.1).
 */

#ifndef _MAIN_H_
#define _MAIN_H_

enum {
	/* Sample light ID  */
	LIGHT_MAX            =    3,
	LIGHT_ID_DIRECTION   =    0,
	LIGHT_ID_POINT       =    1,
	LIGHT_ID_SPOT        =    2,

	LIGHT_OFF            =    0,
	LIGHT_ON             =    1
};

/* For object display  */
void drawDirection(unsigned int diffuse, unsigned int ambient,
	const ScePspFVector3 *vec);
void drawPoint(unsigned int diffuse, unsigned int ambient,
	const ScePspFVector3 *vec);
void drawSpot(unsigned int diffuse, unsigned int ambient,
	const ScePspFVector3 *vec);

/* Spline model */
void drawDolphinS(void);
void drawShellS(void);
void drawDolphinP(void);
void drawShellP(void);

#endif
