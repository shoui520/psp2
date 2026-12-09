/*
 * Self-contained PSP SDK libgu header compatibility layer for ePSP MIPS light.prx.
 * Maps Sony PSP SDK libgu constants and signatures onto pspdev libpspgu.
 */

#ifndef NGP_KERMIT_PSP_LIBGU_H
#define NGP_KERMIT_PSP_LIBGU_H

#include <pspgu.h>

#define SCEGU_PI                     3.14159265358979323846f
#define SCEGU_RAD(deg)               ((deg) * SCEGU_PI / 180.0f)

#define SCEGU_SCR_WIDTH              480
#define SCEGU_SCR_HEIGHT             272
#define SCEGU_SCR_ASPECT             ((float)SCEGU_SCR_WIDTH / (float)SCEGU_SCR_HEIGHT)
#define SCEGU_SCR_OFFSETX            ((4096 - SCEGU_SCR_WIDTH) / 2)
#define SCEGU_SCR_OFFSETY            ((4096 - SCEGU_SCR_HEIGHT) / 2)

#define SCEGU_VRAM_WIDTH             512
#define SCEGU_VRAM_TOP               0x00000000U
#define SCEGU_VRAM_BUFSIZE32         (SCEGU_VRAM_WIDTH * SCEGU_SCR_HEIGHT * 4U)
#define SCEGU_VRAM_BP32_0            ((void *)(SCEGU_VRAM_TOP))
#define SCEGU_VRAM_BP32_1            ((void *)(SCEGU_VRAM_TOP + SCEGU_VRAM_BUFSIZE32))
#define SCEGU_VRAM_BP32_2            ((void *)(SCEGU_VRAM_TOP + (SCEGU_VRAM_BUFSIZE32 * 2U)))

#define SCEGU_IMMEDIATE              GU_DIRECT
#define SCEGU_DISPLAY_ON             GU_TRUE
#define SCEGU_PF8888                 GU_PSM_8888
#define SCEGU_PFIDX4                 GU_PSM_T4

#define SCEGU_CLEAR_ALL              (GU_COLOR_BUFFER_BIT | GU_STENCIL_BUFFER_BIT | GU_DEPTH_BUFFER_BIT)
#define SCEGU_SYNC_FINISH            GU_SYNC_FINISH
#define SCEGU_SYNC_WAIT              GU_SYNC_WAIT

#define SCEGU_GEQUAL                 GU_GEQUAL
#define SCEGU_SMOOTH                 GU_SMOOTH
#define SCEGU_LINEAR                 GU_LINEAR
#define SCEGU_REPEAT                 GU_REPEAT

#define SCEGU_DEPTH_TEST             GU_DEPTH_TEST
#define SCEGU_SCISSOR_TEST           GU_SCISSOR_TEST
#define SCEGU_CULL_FACE              GU_CULL_FACE
#define SCEGU_TEXTURE                GU_TEXTURE_2D
#define SCEGU_LIGHTING               GU_LIGHTING
#define SCEGU_LIGHT0                 GU_LIGHT0
#define SCEGU_LIGHT1                 GU_LIGHT1
#define SCEGU_LIGHT2                 GU_LIGHT2
#define SCEGU_NORMAL_REVERSE_PATCH   GU_PATCH_FACE

#define SCEGU_SEPARATE_SPECULAR_COLOR GU_SEPARATE_SPECULAR_COLOR
#define SCEGU_AMBIENT                GU_AMBIENT
#define SCEGU_DIFFUSE                GU_DIFFUSE
#define SCEGU_SPECULAR               GU_SPECULAR
#define SCEGU_DIFFUSE_AND_SPECULAR   GU_DIFFUSE_AND_SPECULAR

#define SCEGU_LIGHT_DIRECTION        GU_DIRECTIONAL
#define SCEGU_LIGHT_POINT            GU_POINTLIGHT
#define SCEGU_LIGHT_SPOT             GU_SPOTLIGHT

#define SCEGU_MATRIX_PROJECTION      GU_PROJECTION
#define SCEGU_MATRIX_VIEW            GU_VIEW
#define SCEGU_MATRIX_WORLD           GU_MODEL

#define SCEGU_VERTEX_FLOAT           GU_VERTEX_32BITF
#define SCEGU_NORMAL_FLOAT           GU_NORMAL_32BITF
#define SCEGU_TEXTURE_FLOAT          GU_TEXTURE_32BITF
#define SCEGU_INDEX_UBYTE            GU_INDEX_8BIT

#define SCEGU_PRIM_TRIANGLES         GU_TRIANGLES
#define SCEGU_PRIM_TRIANGLE_STRIP    GU_TRIANGLE_STRIP
#define SCEGU_PRIM_TRIANGLE_FAN      GU_TRIANGLE_FAN

#define SCEGU_CLOSE_CLOSE            0
#define SCEGU_OPEN_OPEN              3

#define SCEGU_SINGLE_CLUT            0
#define SCEGU_TEXBUF_NORMAL          0

/* Signature adapters between Sony PSP SDK libgu and pspdev libpspgu */
static inline int sceGuStartCompat(int mode, void *list, int size)
{
	(void)size;
	return sceGuStart(mode, list);
}

static inline void sceGuLightSpotCompat(int light, float exponent, float cutoff,
					const ScePspFVector3 *dir)
{
	sceGuLightSpot(light, dir, exponent, cutoff);
}

void sceGuTrackDrawBuffer(int psm, void *fbp, int fbw);
void *sceGuTrackSwapBuffers(void);
void sceGuDebugPrint(int x, int y, unsigned int col, const char *str);

#define sceGuStart(mode, list, size)          sceGuStartCompat((mode), (list), (size))
#define sceGuLightSpot(n, exp, cutoff, dir)   sceGuLightSpotCompat((n), (exp), (cutoff), (dir))
#define sceGuDrawBuffer(psm, fbp, fbw)        sceGuTrackDrawBuffer((psm), (fbp), (fbw))
#define sceGuSwapBuffers()                    sceGuTrackSwapBuffers()

#endif /* NGP_KERMIT_PSP_LIBGU_H */
