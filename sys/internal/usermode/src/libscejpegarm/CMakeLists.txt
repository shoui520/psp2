psp2_module(${PSP2_TARGET} KIND user COMPILER gcc48 SOURCES
	libscejpegarm.c
	jpegarm_idct_csc.c
	jpegarm_entropy.c
)
set_source_files_properties(
	libscejpegarm.c
	PROPERTIES COMPILE_OPTIONS "-O3;-fno-tree-loop-distribute-patterns;-fno-tree-vectorize;-fno-prefetch-loop-arrays;-fno-ipa-cp-clone"
)
set_source_files_properties(
	jpegarm_idct_csc.c
	PROPERTIES COMPILE_OPTIONS "-O3;-fno-tree-loop-distribute-patterns;-fno-tree-vectorize;-fno-ipa-cp-clone"
)
