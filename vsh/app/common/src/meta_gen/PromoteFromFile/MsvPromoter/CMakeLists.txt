enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/app/common/src/libvideoprofiler/exports.yml
)
psp2_module(vs0_vsh_common_mms_MsvPromoter KIND user COMPILER snc SOURCES
	msv_promoter.cpp
	msv_columns.cpp
	msv_parser.cpp
	msv_db_helper.cpp
	../../../../../../../sys/sdk/target/src/hmac/sha1.c
	../../../../../../../sys/sdk/target/src/hmac/libhmac.c
	../../../../../../../sys/sdk/target/src/sha1/libsha1.c
	../../../../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	../../../../../../../sys/internal/usermode/src/libaes/libaes.c
	../../../../../../../sys/internal/usermode/src/libaes/aes.S
	../../../../../../../toolchains/libsnc/i32ops.c
	../../../../../../../toolchains/libsnc/unwind_pr0.c
	../../../../../../../toolchains/libsnc/unwind_pr1.c
	../../../../../../../toolchains/libsnc/aeabi_div0.c
)
target_include_directories(vs0_vsh_common_mms_MsvPromoter BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/sys/sdk/target/include"
	"${PSP2_SRC}/sys/sdk/target/src/hmac"
)
target_compile_definitions(vs0_vsh_common_mms_MsvPromoter PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_vsh_common_mms_MsvPromoter PRIVATE -Wl,--gc-sections)
set_source_files_properties(
	../../../../../../../sys/sdk/target/src/hmac/sha1.c
	../../../../../../../sys/sdk/target/src/hmac/libhmac.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder"
)
set_source_files_properties(
	../../../../../../../sys/sdk/target/src/sha1/libsha1.c
	../../../../../../../sys/internal/usermode/src/libaes/libaes.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
# libSceAes as Sony built it: GCC -O3 with loop prefetching and no memcpy loop distribution.
set_property(SOURCE ../../../../../../../sys/internal/usermode/src/libaes/libaes.c APPEND PROPERTY COMPILE_OPTIONS
	-O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)
set_source_files_properties(
	../../../../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	../../../../../../../sys/internal/usermode/src/libaes/aes.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
# Sony's WriteToDb calls paf::string's destructor out of line: the inliner's per-function growth cap was lower.
set_source_files_properties(msv_promoter.cpp PROPERTIES COMPILE_OPTIONS "-Xinlinemaxsize=1000")
set_source_files_properties(
	../../../../../../../toolchains/libsnc/i32ops.c
	PROPERTIES COMPILE_DEFINITIONS LIBSNC_OMIT_MODULO
)
