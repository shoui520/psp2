enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/app/common/src/mms/SensMe/exports.yml
)
psp2_module(vs0_vsh_common_mms_AACPromoter KIND user COMPILER snc SOURCES
	../music_module_loader.cpp
	mp4_parser.cpp
	aac_promoter.cpp
	../Mp3Promoter/id3_parser.cpp
	../id3_genre.cpp
	../music_heap.cpp
	../music_file_info.cpp
	../music_db_writer.cpp
	../buffered_file_reader.cpp
	../sensme_client.cpp
	../text_encoding.cpp
	../../../../../../../sys/sdk/target/src/libsnc/i64ops.c
	../../../../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
	../../../../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
)
target_include_directories(vs0_vsh_common_mms_AACPromoter BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
)
target_compile_definitions(vs0_vsh_common_mms_AACPromoter PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_vsh_common_mms_AACPromoter PRIVATE -Wl,--gc-sections
	# psp2ld kept these, which nothing in the module calls
	-Wl,--undefined=_ZN7metagen17MusicFileInfoUtilC2Ev -Wl,--undefined=_ZN7metagen17MusicFileInfoUtilD2Ev
	-Wl,--undefined=_ZN7metagen13MusicDbWriterC2Ev -Wl,--undefined=_ZN7metagen13MusicDbWriterD2Ev
	-Wl,--undefined=_ZN7metagen21TextEncodingConverterC2Ev -Wl,--undefined=_ZN7metagen21TextEncodingConverterD2Ev
	-Wl,--undefined=_ZN7metagen12SensMeClientC2Ev)
set_source_files_properties(
	../../../../../../../sys/sdk/target/src/libsnc/i64ops.c
	PROPERTIES COMPILE_DEFINITIONS LIBSNC_OMIT_SIGNED_DIVISION COMPILE_OPTIONS -Xssp=all
)
set_source_files_properties(
	../../../../../../../sys/sdk/target/src/libsnc/i32ops.c
	PROPERTIES COMPILE_DEFINITIONS LIBSNC_OMIT_MODULO
)
set_source_files_properties(
	../music_module_loader.cpp
	../buffered_file_reader.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
set_source_files_properties(aac_promoter.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
