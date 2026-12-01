# SceNpFriendPrivacyLevel (vs0:sys/external/np_friend_privacylevel.suprx), built by Sony with SNC 3.57.
set(MODULE_IMPORT_NAMES vsh/paf/exports.yml)
psp2_module(vs0_sys_external_np_friend_privacylevel KIND user COMPILER snc SOURCES
	privacy_level.c
	message_setting.c
	status_client.c
	../../../../../../sys/sdk/target/src/sha1/libsha1.c
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
	../../../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
)
# Sony kept helper functions out-of-line across small TUs; disable SNC auto-inlining
set_source_files_properties(privacy_level.c message_setting.c status_client.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
# the SDK's libSceSha1, which Sony built with GCC and without stack guards
set_source_files_properties(../../../../../../sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(../../../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
