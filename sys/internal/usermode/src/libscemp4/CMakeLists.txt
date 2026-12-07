enable_language(CXX)

psp2_module(vs0_sys_external_libscemp4 KIND user COMPILER snc SOURCES
	mp4_api.cpp
	mp4_demux.cpp
	mp4_codec.cpp
	mp4_stream_reader.cpp
	mp4_fragment.cpp
	mp4_sample_table.cpp
	mp4_atom.cpp
	mp4_movie.cpp
	../../../../sdk/target/src/libsnc/i64ops.c
	../../../../sdk/target/src/libsnc/i64shr.c
	../../../../sdk/target/src/libsnc/i32ops.c
	../../../../sdk/target/src/libsnc/aeabi_div0.c
	../../../../sdk/target/src/libsnc/unwind_pr0.c
	../../../../sdk/target/src/libsnc/unwind_pr1.c
	../../../../sdk/target/src/libsnc/unwind_pr2.c
)
set_source_files_properties(
	../../../../sdk/target/src/libsnc/i64ops.c
	../../../../sdk/target/src/libsnc/i64shr.c
	../../../../sdk/target/src/libsnc/i32ops.c
	mp4_sample_table.cpp
	PROPERTIES COMPILE_DEFINITIONS PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_libscemp4 PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=__i64_shift_right_1bit
	-Wl,--undefined=__modsi3
	-Wl,--undefined=__umodsi3
	-Wl,--undefined=__aeabi_unwind_cpp_pr2
	-Wl,--undefined=mp4ReadTrackSampleCompat
	-Wl,--undefined=mp4DefaultZeroCallback
	-Wl,--undefined=mp4DefaultMspaceAlloc
	-Wl,--undefined=mp4DefaultMspaceFree
	-Wl,--undefined=_ZN15Mp4ListIteratorI12Mp4SidxEntryED1Ev
	-Wl,--undefined=_ZN15Mp4ListIteratorI12Mp4SidxEntryED0Ev
	-Wl,--undefined=_ZN18Mp4FragmentManager17getSidxEntryConstEj
	-Wl,--undefined=_ZN20Mp4TimeToSampleTableD1Ev
	-Wl,--undefined=_ZN18Mp4SampleSizeTableC2Ev
	-Wl,--undefined=_ZN18Mp4SyncSampleTable18findNextSyncSampleEi
	-Wl,--undefined=_ZN18Mp4SyncSampleTableC2Ev
	-Wl,--undefined=_ZN18Mp4SyncSampleTableD2Ev
	-Wl,--undefined=_ZN20Mp4TimeToSampleTable16mediaTimeToTicksEx
	-Wl,--undefined=_ZN20Mp4TimeToSampleTable16ticksToMediaTimeEx
	-Wl,--undefined=_ZN20Mp4TimeToSampleTableC2Ev
)
