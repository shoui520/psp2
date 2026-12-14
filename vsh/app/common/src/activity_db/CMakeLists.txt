enable_language(CXX)
# SceActivityDb (vs0:sys/external/activity_db.suprx), built by Sony with SNC 3.57 in C++ on paf
# and dbutil. No debug record names its files; they are ours, split by what each part does.
set(MODULE_IMPORT_NAMES vsh/paf/exports.yml vsh/app/common/src/dbutil/exports.yml
	vsh/app/common/src/np/activity/exports.yml vsh/app/common/src/np/np_manager/exports.yml)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	module.c
	activity_db_access.cpp activity_db_query.cpp activity_db_open.cpp
	activity_db_daemon.cpp activity_db_net.cpp activity_db_netqueue.cpp
	activity_db_sync.cpp activity_db_queue.cpp activity_db_npaccess.cpp
	activity_db_databases.cpp
	../np/np_activity_sdk/np_activity_utf8.cpp
	activity_db_post.cpp
	../np/np_activity_sdk/np_activity_ipc_client.cpp
	../np/np_community/np_community.c
	activity_db_init.c
	../../../../../sys/sdk/target/src/hmac/sha1.c
	../../../../../sys/sdk/target/src/hmac/libhmac.c
	../../../../../sys/sdk/target/src/sha1/libsha1.c
	../../../../../sys/sdk/target/src/libsnc/weak_calls.c
	../../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
)
target_include_directories(${PSP2_TARGET} PRIVATE "${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf" "${PSP2_SRC}/contrib/sqlite-3.7.6.3" "${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/sys/internal/usermode/src")
# Sony linked with psp2ld --strip-unused
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED)
target_link_options(${PSP2_TARGET} PRIVATE -Wl,--gc-sections
	# psp2ld kept these, which nothing in the module calls
	-Wl,--undefined=_ZN21ActivityDbQueryHandle11GetCommentsEPN3paf6vectorIxNS0_9allocatorIxEEEEPNS1_I22ActivityDbQueryCommentNS2_IS6_EEEE -Wl,--undefined=sceHmacSha1BlockInit
	-Wl,--undefined=sceHmacSha1BlockResult -Wl,--undefined=sceHmacSha1BlockUpdate
	-Wl,--undefined=screenShotForwardOff -Wl,--undefined=screenShotForwardOn)
# The SDK's libSceHmac and libSceSha1, which Sony built with GCC and without stack guards
set_source_files_properties(
	../../../../../sys/sdk/target/src/hmac/sha1.c
	../../../../../sys/sdk/target/src/hmac/libhmac.c
	../../../../../sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
# both of SNC's forwarding stubs
set_source_files_properties(../../../../../sys/sdk/target/src/libsnc/weak_calls.c
	PROPERTIES COMPILE_DEFINITIONS SNC_WEAK_CALLS_ON)
set_source_files_properties(../../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
