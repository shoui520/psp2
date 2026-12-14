# SceLibFflMp4 (vs0:vsh/common/libFflMp4.suprx), built by Sony with SNC 3.57: the FFL MP4
# library, its MP4 parser (the VuMp4 code of libSenvuabsFFsdk) and its FF4 muxer (the FF4 code
# of libSceMp4Rec) behind one export library. The two libraries' sources are shared.
psp2_module(vs0_vsh_common_libFflMp4 KIND user COMPILER snc SOURCES
	libFflMp4.c
	fflmp4_stco.c
	fflmp4_cache.c
	fflmp4_ctts.c
	fflmp4_stsc.c
	fflmp4_stss.c
	fflmp4_stsz.c
	fflmp4_stts.c
	fflmp4_stz2.c
	fflmp4_track.c
	fflmp4_frag.c
	fflmp4_box.c
	fflmp4_list.c
	fflmp4_parse.c
	../libSenvuabsFFsdk/vump4_util.c
	../libSenvuabsFFsdk/vump4_sgpd.c
	../libSenvuabsFFsdk/vump4_free.c
	../libSenvuabsFFsdk/vump4_list.c
	../libSenvuabsFFsdk/vump4_parse_top.c
	../libSenvuabsFFsdk/vump4_seg.c
	../libSenvuabsFFsdk/vump4_free_box.c
	../libSenvuabsFFsdk/vump4_parse_media.c
	../libSenvuabsFFsdk/vump4_parse_sample.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_session.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_writer.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_box.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_moov.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_trak.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_mdia.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_minf.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_stbl.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_stsd.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_moof.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_mfra.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_uuid.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_util.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
)
target_compile_definitions(vs0_vsh_common_libFflMp4 PRIVATE PSP2_STRIP_UNUSED VUMP4_FF4_SESSION)
target_link_options(vs0_vsh_common_libFflMp4 PRIVATE -Wl,--gc-sections
	# psp2ld kept these, which nothing in the module calls
	-Wl,--undefined=__umodsi3)
set_source_files_properties(
	fflmp4_track.c
	fflmp4_parse.c
	fflmp4_frag.c
	../libSenvuabsFFsdk/vump4_util.c
	../libSenvuabsFFsdk/vump4_sgpd.c
	../libSenvuabsFFsdk/vump4_list.c
	../libSenvuabsFFsdk/vump4_parse_top.c
	../libSenvuabsFFsdk/vump4_parse_media.c
	../libSenvuabsFFsdk/vump4_parse_sample.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
set_source_files_properties(
	../libSenvuabsFFsdk/vump4_free.c
	../libSenvuabsFFsdk/vump4_seg.c
	../libSenvuabsFFsdk/vump4_free_box.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=16
)
target_include_directories(vs0_vsh_common_libFflMp4 PRIVATE
	"${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4"
	"${PSP2_SRC}/vsh/app/common/src/libSenvuabsFFsdk")
set_source_files_properties(
	fflmp4_cache.c
	fflmp4_stz2.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_writer.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_box.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_moov.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_stbl.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_stsd.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_moof.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_mfra.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=20
)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_trak.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/ff4/ff4_uuid.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=28
)
# Sony built the 64-bit helpers with stack guards on every function
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c PROPERTIES COMPILE_OPTIONS -Xssp=all)
