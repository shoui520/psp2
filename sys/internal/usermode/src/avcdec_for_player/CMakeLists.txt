# SceAvcdecForPlayer (vs0:sys/external/avcdec_for_player.suprx), built by Sony with GCC -O3.
psp2_module(${PSP2_TARGET} KIND user COMPILER gcc48 SOURCES
	avcdec_for_player.c
)
set_source_files_properties(avcdec_for_player.c PROPERTIES COMPILE_OPTIONS "-O3;-fno-crossjumping")
