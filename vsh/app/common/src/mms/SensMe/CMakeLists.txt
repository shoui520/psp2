enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
)
psp2_module(vs0_vsh_common_mms_SensMe KIND user COMPILER snc SOURCES
	sensme_api.cpp
	sensme_stream.cpp
	sensme_id3.cpp
	sensme_mp4.cpp
	sensme_wma.cpp
	sensme_classify.cpp
	sensme_smfmf.cpp
	../../../../../../toolchains/libsnc/unwind_pr0.c
	../../../../../../toolchains/libsnc/unwind_pr1.c
	../../../../../../toolchains/libsnc/aeabi_div0.c
)
target_include_directories(vs0_vsh_common_mms_SensMe BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
set_source_files_properties(
	sensme_stream.cpp
	../../../../../../toolchains/libsnc/unwind_pr0.c
	../../../../../../toolchains/libsnc/unwind_pr1.c
	../../../../../../toolchains/libsnc/aeabi_div0.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_STRIP_UNUSED
)
target_link_options(vs0_vsh_common_mms_SensMe PRIVATE -Wl,--gc-sections)
set_source_files_properties(
	sensme_classify.cpp
	sensme_smfmf.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
# Sony compiled each SensMe class family in its own TU; allow tiny D0/D2/C1 wrappers to
# inline while keeping cross-class base ctors/dtors and helpers out of line.
set_source_files_properties(sensme_mp4.cpp PROPERTIES COMPILE_OPTIONS
	"-Xautoinlinesize=8;-Xnoinline=_ZN6sensme10Mp4BoxBodyD2Ev+_ZN6sensme10IsProfUuidEPNS_12Mp4BoxHeaderE+_ZN6sensme12SkipFullBox8EPNS_11InputStreamEi+_ZN6sensme12SkipNoHeaderEPNS_11InputStreamEi+_ZN6sensme14SkipStsdHeaderEPNS_11InputStreamEi+_ZN6sensme18IsEa3ContainerUuidEPNS_12Mp4BoxHeaderE+_ZN6sensme9IsCovrBoxEPNS_12Mp4BoxHeaderE+_ZN6sensme9IsIlstBoxEPNS_12Mp4BoxHeaderE+_ZN6sensme9IsMdiaBoxEPNS_12Mp4BoxHeaderE+_ZN6sensme9IsMetaBoxEPNS_12Mp4BoxHeaderE+_ZN6sensme9IsMinfBoxEPNS_12Mp4BoxHeaderE+_ZN6sensme9IsMoovBoxEPNS_12Mp4BoxHeaderE+_ZN6sensme9IsStblBoxEPNS_12Mp4BoxHeaderE+_ZN6sensme9IsStsdBoxEPNS_12Mp4BoxHeaderE+_ZN6sensme9IsTrakBoxEPNS_12Mp4BoxHeaderE+_ZN6sensme9IsUdtaBoxEPNS_12Mp4BoxHeaderE+_ZN6sensme12Mp4BoxHeaderD1Ev+_ZN6sensme12Mp4BoxHeaderC2Ev+_ZN6sensme12Mp4BoxHeaderD2Ev+_ZN6sensme18MP4MediaFileReaderD1Ev+_ZN6sensme18MP4MediaFileReaderD2Ev+_ZN6sensme18MP4MediaFileReader5CloseEv+_ZN6sensme12Mp4BoxHeader11GetBodySizeEv+_ZNK6sensme12Mp4BoxHeader11GetBodySizeEv+_ZNK6sensme12Mp4BoxHeader13GetHeaderSizeEv+_ZN6sensme12Mp4BoxHeader13GetHeaderSizeEv+_ZN6sensme22MP4MediaFileReaderBaseD2Ev"
)
set_source_files_properties(sensme_id3.cpp PROPERTIES COMPILE_OPTIONS
	"-Xautoinlinesize=4;-Xnoinline=_ZN6sensme12Id3FrameBodyD2Ev+_ZN6sensme14Id3FrameHeaderD2Ev+_ZN6sensme15Id3PicFrameBaseD2Ev+_ZN6sensme22ID3MediaFileReaderBaseD2Ev+_ZN6sensme14Id3FrameHeader11GetBodySizeEv+_ZN6sensme14Id3FrameHeader13GetHeaderSizeEv+_ZN6sensme12Id3FrameBodyD1Ev+_ZN6sensme14Id3FrameHeaderD1Ev+_ZN6sensme15Id3PicFrameBaseD1Ev+_ZN6sensme18ID3MediaFileReader5CloseEv+_ZNK6sensme14Id3FrameHeader11GetBodySizeEv+_ZNK6sensme14Id3FrameHeader13GetHeaderSizeEv"
)
set_source_files_properties(sensme_wma.cpp PROPERTIES COMPILE_OPTIONS
	"-Xautoinlinesize=4;-Xnoinline=_ZN6sensme17AsfExtContentBodyD2Ev+_ZN6sensme14AsfMetaLibBodyD2Ev+_ZN6sensme22WMAMediaFileReaderBaseD2Ev+_ZN6sensme17AsfExtContentBodyD1Ev+_ZN6sensme14AsfMetaLibBodyD1Ev+_ZN6sensme18WMAMediaFileReader5CloseEv+_ZN6sensme18WMAMediaFileReaderD1Ev+_ZN6sensme18WMAMediaFileReaderD2Ev+_ZN6sensme10GetAsfGuidEi"
)
