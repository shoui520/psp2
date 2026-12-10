# SceVideoProfiler (vs0:vsh/common/libvideoprofiler.suprx), built by Sony with SNC: a video's
# profile (its MP4 file, timed text and DRM) for the video player and content_operation.
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	sys/internal/usermode/src/libSceXml/exports.yml
)
psp2_module(vs0_vsh_common_libvideoprofiler KIND user COMPILER snc SOURCES
	libvideoprofiler.c
	ttml_element.cpp
	ttml.cpp
	videoprofiler_memory.cpp
)
target_include_directories(vs0_vsh_common_libvideoprofiler BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
)
target_compile_definitions(vs0_vsh_common_libvideoprofiler PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_vsh_common_libvideoprofiler PRIVATE -Wl,--gc-sections)
