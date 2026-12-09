#ifndef NGP_KERMIT_SHADERS_H
#define NGP_KERMIT_SHADERS_H

#include "sce_gxm.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Compiled GXP shaders embedded via psp2cgc (tools/cgc.py) + assembler .incbin */

/* factTest shaders (test_gxm.c, objectTest.cpp, compassTest.cpp) */
extern const SceGxmProgram _binary_clear_v_gxp_start;
extern const SceGxmProgram _binary_clear_f_gxp_start;
extern const SceGxmProgram _binary_clear_2d_v_gxp_start;
extern const SceGxmProgram _binary_clear_black_f_gxp_start;
extern const SceGxmProgram _binary_basic_v_gxp_start;
extern const SceGxmProgram _binary_basic_wvp_v_gxp_start;
extern const SceGxmProgram _binary_basic_f_gxp_start;
extern const SceGxmProgram _binary_oriduru_v_gxp_start;
extern const SceGxmProgram _binary_oriduru_f_gxp_start;
extern const SceGxmProgram _binary_quad2d_v_gxp_start;
extern const SceGxmProgram _binary_quad2d_f_gxp_start;

/* libpd/gpuTest shaders (gpuTest/gpuTest.cpp) */
extern const SceGxmProgram _binary_albedo_0_f_gxp_start;
extern const SceGxmProgram _binary_albedo_0_rand_f_gxp_start;
extern const SceGxmProgram _binary_albedo_1_f_gxp_start;
extern const SceGxmProgram _binary_albedo_1_rand_f_gxp_start;
extern const SceGxmProgram _binary_albedo_2_rand_f_gxp_start;
extern const SceGxmProgram _binary_displace_0_v_gxp_start;
extern const SceGxmProgram _binary_displace_0_rand_v_gxp_start;
extern const SceGxmProgram _binary_displace_1_v_gxp_start;
extern const SceGxmProgram _binary_displace_1_rand_v_gxp_start;
extern const SceGxmProgram _binary_displace_2_v_gxp_start;
extern const SceGxmProgram _binary_displace_2_rand_v_gxp_start;

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_SHADERS_H */
