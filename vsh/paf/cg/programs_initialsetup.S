/*
 * PAF 2014 GPU programs statically linked into SceInitialSetup (particles + earth).
 */

	.macro PROGRAM symbol, file
	.section .rodata.\symbol, "a"
	.balign 4
	.global \symbol
	.type \symbol, %object
\symbol:
	.incbin "\file"
	.size \symbol, . - \symbol
	.endm

	PROGRAM _ZN3paf5graph19ParticlesVertShader8s_binaryE, "drawobj/particles/particles.vp.gxp"
	PROGRAM _ZN3paf5graph19ParticlesFragShader8s_binaryE, "drawobj/particles/particles.fp.gxp"
	PROGRAM _ZN3paf5graph24ParticlesGlareVertShader8s_binaryE, "drawobj/particles/particles_glare.vp.gxp"
	PROGRAM _ZN3paf5graph24ParticlesGlareFragShader8s_binaryE, "drawobj/particles/particles_glare.fp.gxp"
	PROGRAM _ZN3paf5graph30ParticlesFrontFacingVertShader8s_binaryE, "drawobj/particles/particles_front_facing.vp.gxp"
	PROGRAM _ZN3paf5graph24ParticlesDebugVertShader8s_binaryE, "drawobj/particles/particles_debug.vp.gxp"
	PROGRAM _ZN3paf5graph24ParticlesDebugFragShader8s_binaryE, "drawobj/particles/particles_debug.fp.gxp"
	PROGRAM _ZN3paf5graph15EarthVertShader8s_binaryE, "drawobj/earth/earth.vp.gxp"
	PROGRAM _ZN3paf5graph15EarthFragShader8s_binaryE, "drawobj/earth/earth.fp.gxp"
