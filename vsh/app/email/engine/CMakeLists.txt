enable_language(CXX)
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/sqlite/exports.yml)
set(email_sdk ${PSP2_SRC}/sys/sdk/target/src)
set(email_crypto
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${email_sdk}/hmac/libhmac.c
	${email_sdk}/md5/libmd5.c
	${email_sdk}/md5/md5.S
)
set(email_runtime
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
)
set(email_ces ${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src)
set(email_unicode
	${email_ces}/UCS/UTF8.c
	${email_ces}/UCS/UTF16.c
	${email_ces}/UCS/UTF16_UTF8.c
	${email_ces}/UCS/UTF16BE.c
	${email_ces}/UCS/UTF16BE_UTF8.c
	${email_ces}/ces_context.c
	${email_ces}/UCS/ces_ucs_context.c
	${email_ces}/SBCS/ISO_646/ASCII.c
	${email_ces}/SBCS/ces_sbcs_profile.c
	${email_ces}/SBCS/Sbc_UCS.c
	${email_ces}/JIS/JIS_X_0201_Katakana.c
	${email_ces}/JIS/jis1990_Ext_FromUcs.c
	${email_ces}/JIS/jis1990_Ext_row85_94.c
	${email_ces}/JIS/jis2004_FromUcs.c
	${email_ces}/DBCS/DBCS.c
)
psp2_module(vs0_app_NPXS10072_email_engine KIND user COMPILER snc SOURCES
	email_engine.c
	IbisMailEngine/src/IbisMailEngine/EventRequest.cpp
	IbisMailEngine/src/IbisMailEngine/EventResultBase.cpp
	IbisMailEngine/src/IbisMailEngine/EventResult.cpp
	IbisMailEngine/src/IbisMailEngine/PRXMain.cpp
	IbisMailEngine/src/IbisMailEngine/PRXObjects.cpp
	IbisMailEngine/src/Data/Account.cpp
	IbisMailEngine/src/Data/Attachment.cpp
	IbisMailEngine/src/Data/MessageBody.cpp
	IbisMailEngine/src/Data/Folder.cpp
	IbisMailEngine/src/Data/MessagePartInfo.cpp
	IbisMailEngine/src/Data/MessageStatus.cpp
	IbisMailEngine/src/Data/DraftMessage.cpp
	IbisMailEngine/src/Data/Message.cpp
	IbisMailEngine/src/Data/MessagePart.cpp
	IbisMailEngine/src/Data/ServerCheckResult.cpp
	IbisMailEngine/src/Data/SearchCondition.cpp
	IbisMailEngine/src/Data/BaseSetting.cpp
	IbisMailEngine/src/Data/SmtpInfo.cpp
	IbisMailEngine/src/Data/Connection.cpp
	IbisMailEngine/src/Utility/Integer.cpp
	IbisMailEngine/src/Utility/List.cpp
	IbisMailEngine/src/Utility/MessagePath.cpp
	IbisMailEngine/src/Utility/Mutex.cpp
	IbisMailEngine/src/Utility/StringBase.cpp
	IbisMailEngine/src/Utility/Object.cpp
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${email_crypto}
	${email_runtime}
	${email_unicode}
	${email_sdk}/sfmt19937/sfmt19937.c
)
set_source_files_properties(${email_crypto} PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
set_source_files_properties(
	${email_sdk}/hmac/libhmac.c
	${email_sdk}/md5/libmd5.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	PROPERTIES COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")
set_property(SOURCE ${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	APPEND PROPERTY COMPILE_OPTIONS -O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)
target_include_directories(vs0_app_NPXS10072_email_engine PRIVATE "${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/paf/include")

set_source_files_properties(IbisMailEngine/src/IbisMailEngine/EventRequest.cpp
	IbisMailEngine/src/IbisMailEngine/PRXObjects.cpp
	IbisMailEngine/src/IbisMailEngine/EventResultBase.cpp
	IbisMailEngine/src/IbisMailEngine/EventResult.cpp
	IbisMailEngine/src/Data/Account.cpp
	IbisMailEngine/src/Data/Attachment.cpp
	IbisMailEngine/src/Data/MessageBody.cpp
	IbisMailEngine/src/Data/Folder.cpp
	IbisMailEngine/src/Data/MessagePartInfo.cpp
	IbisMailEngine/src/Data/MessageStatus.cpp
	IbisMailEngine/src/Data/DraftMessage.cpp
	IbisMailEngine/src/Data/Message.cpp
	IbisMailEngine/src/Data/MessagePart.cpp
	IbisMailEngine/src/Data/ServerCheckResult.cpp
	IbisMailEngine/src/Data/SearchCondition.cpp
	IbisMailEngine/src/Data/BaseSetting.cpp
	IbisMailEngine/src/Data/SmtpInfo.cpp
	IbisMailEngine/src/Utility/Integer.cpp
	IbisMailEngine/src/Utility/List.cpp
	IbisMailEngine/src/Utility/MessagePath.cpp
	IbisMailEngine/src/Utility/Mutex.cpp
	IbisMailEngine/src/Utility/StringBase.cpp
	IbisMailEngine/src/Utility/Object.cpp ${email_runtime} PROPERTIES
	COMPILE_DEFINITIONS PSP2_STRIP_UNUSED)

set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES COMPILE_OPTIONS -Xssp=all)

set_source_files_properties(${email_unicode} PROPERTIES
	INCLUDE_DIRECTORIES "${email_ces}" COMPILE_OPTIONS -Xautoinlinesize=40
	COMPILE_DEFINITIONS PSP2_STRIP_UNUSED)

# Keep the original entry points until their callers are built.
target_link_options(vs0_app_NPXS10072_email_engine PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=_ZN10StringBase5ClearEv
	-Wl,--undefined=_ZN10StringBase9GetBufferEv
	-Wl,--undefined=_ZNK10StringBase11GetHashCodeEv
	-Wl,--undefined=_ZNK10StringBaseeqERKS_
	-Wl,--undefined=_ZNK10StringBase6CharAtEi
	-Wl,--undefined=_ZN10StringBase6AppendEPKS_
	-Wl,--undefined=_ZN10StringBase6AppendEc
	-Wl,--undefined=_ZN10StringBase6InsertEiPKS_
	-Wl,--undefined=_ZN10StringBase6InsertEic
	-Wl,--undefined=_ZNK10StringBase7IsEmptyEv
	-Wl,--undefined=_ZNK10StringBase10StartsWithEPKci
	-Wl,--undefined=_ZNK10StringBase8EndsWithEPKc
	-Wl,--undefined=_ZNK10StringBase6EqualsEPKci
	-Wl,--undefined=_ZNK10StringBase16EqualsIgnoreCaseEPKci
	-Wl,--undefined=_ZNK10StringBase7IndexOfEPKci
	-Wl,--undefined=_ZNK10StringBase11LastIndexOfEPKci
	-Wl,--undefined=_ZN11IbisIntegerC1Ei
	-Wl,--undefined=_ZNK11IbisInteger11EqualsValueEPKS_
	-Wl,--undefined=_ZN11IbisInteger8ParseIntEPKci
	-Wl,--undefined=_ZN11IbisInteger11ToHexStringEi
	-Wl,--undefined=_ZN11EmailFolderC1Ev
	-Wl,--undefined=_ZN20EmailMessagePartInfoC1Ev
	-Wl,--undefined=_ZN18EmailMessageStatusC1Ev
	-Wl,--undefined=_ZN12EmailMessageC1Ev
	-Wl,--undefined=_ZN12EmailMessage14BuildMhtmlPathEi
	-Wl,--undefined=_ZN16EmailMessagePartC1Ev
	-Wl,--undefined=_ZN22EmailServerCheckResultC1Ev
	-Wl,--undefined=_ZN20EmailSearchConditionC1Ev
	-Wl,--undefined=_ZN20EmailSearchCondition12SetMatchTypeEii
	-Wl,--undefined=_ZNK20EmailSearchCondition12GetMatchTypeEi
	-Wl,--undefined=_ZN20EmailSearchCondition13AppendKeywordEiPKc
	-Wl,--undefined=_ZNK20EmailSearchCondition10GetKeywordEi
	-Wl,--undefined=_ZNK20EmailSearchCondition7HasFlagEi
	-Wl,--undefined=_ZN11MessageBodyC1EPKc
	-Wl,--undefined=_ZN16UpdateDateResultC1EP11SceDateTime
	-Wl,--undefined=_ZN19MessageBufferIDListC1EPii
	-Wl,--undefined=_ZN21MessageListInitResultC1Ev
	-Wl,--undefined=_ZN21MessageListInitResult8SetCountEi
	-Wl,--undefined=_ZN21MessageListInitResult9SetListIDEi
	-Wl,--undefined=_ZN15EventResultBaseC1Eii
	-Wl,--undefined=_ZN15EventResultBaseC1EiiP10IbisObject
	-Wl,--undefined=_ZN15EventResultBaseC1EiiiiPKcS1_i
	-Wl,--undefined=_ZN11MessageBody6AppendEPKci
	-Wl,--undefined=_ZN15EmailAttachmentC1EPK10StringBaseS2_S2_i
	-Wl,--undefined=sceCesRefersUcsProfileAscii
	-Wl,--undefined=sceCesRefersUcsProfileJisX0201Katakana
	-Wl,--undefined=_sceCesJisMenKuTenNECExFromUcs
	-Wl,--undefined=_sceCesSJisRow_85_94_ToUcs4
	-Wl,--undefined=_sceCesSJisRow_95_120_ToUcs4
	-Wl,--undefined=_sceCesJIS2004_Ucs_3000_30FF_To_JisMenkuten
	-Wl,--undefined=_sceCesJIS2004_Ucs_4E00_9FFF_To_JisMenkuten
	-Wl,--undefined=_sceCesJIS2004_Ucs_FF01_FF60_To_JisMenkuten
	-Wl,--undefined=_sceCesJIS2004_Ucs_Other_ToJisMenKuten
	-Wl,--undefined=_sceCesIndexUcsDB_getIndex
	-Wl,--undefined=_sceCesIndexUcsDB_getUcs4
	-Wl,--undefined=_sceCesUcsDbcDB_getDbc
	-Wl,--undefined=sceCesUtf16ToCopyAndUcs
	-Wl,--undefined=sceCesUcs2ToUtf16
	-Wl,--undefined=sceCesUtf16ToUcs2
	-Wl,--undefined=sceCesUtf32ToUtf16
	-Wl,--undefined=sceCesUtf16ToUtf32
	-Wl,--undefined=sceCesUtf16ToUcsUtf8
	-Wl,--undefined=sceCesUtf8ToUcsUtf16
	-Wl,--undefined=sceCesUtf16beToUcsUtf8
	-Wl,--undefined=sceCesUcs4ToUtf8
	-Wl,--undefined=sceCesUtf8CheckCode
	-Wl,--undefined=sceCesUtf8ToCopyAndUcs
	-Wl,--undefined=sceCesUtf8ToUcs2
	-Wl,--undefined=sceCesUtf8ToUcs4
	-Wl,--undefined=_sceCesStrContextInit
	-Wl,--undefined=sceCesSetErrorOperation
	-Wl,--undefined=sceCesUcsContextInit
	-Wl,--undefined=sceCesUcsSetReplacementCharCode
	-Wl,--undefined=sceCesUcsSetUtf32StrEndian
	-Wl,--undefined=sceCesUcs2ToUtf8
	-Wl,--undefined=_sceCesStrResetReport
	-Wl,--undefined=_sceCesStrSetFilterEscSeq
	-Wl,--undefined=sceCesUcsSetUtf16StrEndian
	-Wl,--undefined=sceCesSetReplacementCharUCode
	-Wl,--undefined=__divsi3
	-Wl,--undefined=__umodsi3
	-Wl,--undefined=__udivdi3
	-Wl,--undefined=__ashldi3
	-Wl,--undefined=__lshrdi3
	-Wl,--undefined=__u64_shift_right_1bit
	-Wl,--undefined=email_sqlite3_open_v2
	-Wl,--undefined=__aeabi_unwind_cpp_pr0
	-Wl,--undefined=__aeabi_unwind_cpp_pr1
	-Wl,--undefined=sceSfmt19937GenRand32
	-Wl,--undefined=sceAesScheduleKey
	-Wl,--undefined=sceMd5Digest
	-Wl,--undefined=_sceHmacCommonDigest
	-Wl,--undefined=_ZN16EmailConsoleInfoC1Ev
	-Wl,--undefined=_ZN16EmailConsoleInfo10AddCounterEi
	-Wl,--undefined=_ZN16EmailConsoleInfo18AddMessageCountersEiii
	-Wl,--undefined=_ZN16EmailConsoleInfo16AddAccountCountsEiiii
	-Wl,--undefined=_ZN16EmailConsoleInfo12SetAutoFetchEi
)
