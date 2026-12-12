enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	location_permission.cpp
	location_permission_ipc.cpp
	../../../livespace_db/appinfo_sclient_g.cpp
	../../../livespace_db/appinfo_sclient_impl_g.cpp
	../../../livespace_db/appdb.cpp
	../../../livespace_db/appinfo_listener.cpp
	../../../livespace_db/module.c
	../../../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
)
target_include_directories(${PSP2_TARGET} BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/sys/internal/usermode/src"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED)
target_link_options(${PSP2_TARGET} PRIVATE -Wl,--gc-sections)
