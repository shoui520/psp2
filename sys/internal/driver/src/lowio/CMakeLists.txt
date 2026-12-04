# SceLowio implementation; strict whole-module verification remains open.
# Sony built it at -O3: DsiShortWrite stores its constant command words as one
# NEON vector, the DSI VIC search and FIFO copies are fully unrolled, and the
# I2C and pixel clock helpers are inlined into every caller.
# Sources in Sony's link order (text, rodata and bss follow it). Each file's data is
# laid out in definition order (-fno-toplevel-reorder: the pixel clock tables and the
# shared pointers are in Sony's image in source order), and the shared globals sit in
# .bss at lowio_state's place, not after everything (no COMMON symbols).
set(MODULE_COMPILE_OPTIONS -O3 -fno-common -fno-toplevel-reorder)
psp2_module(os0_kd_lowio KIND kernel COMPILER gcc48 SOURCES
	smc.S
	lowio.c
	lowio_state.c
	pervasive.c
	pervasive_clock.c
	gpio.c
	pwm.c
	i2c.c
	secure_controls.c
	cdram.c
	dsi.c
	iftu.c
	csi.c
)
