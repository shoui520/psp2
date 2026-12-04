enable_language(CXX)
# SceTwitterDialogPlugin (vs0:sys/external/libcdlg_twitter.suprx), built by Sony with SNC 3.57
# in C++: the Twitter tweet common dialog plugin. Its paf imports take libpaf's link names.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
psp2_module(vs0_sys_external_libcdlg_twitter KIND user COMPILER snc SOURCES
	twitter_dialog_plugin.cpp
	tw_lx_json.cpp
	tw_lx_multipart.cpp
	tw_lx_api.cpp
	../tw_login_dialog/tw_lx_util.cpp
	../tw_login_dialog/tw_lx_http.cpp
	../tw_login_dialog/tw_lx_oauth.cpp
	../tw_login_dialog/tw_dialog_common.cpp
	../msg_dialog/msg_dialog_util.cpp
	../../../../sys/sdk/target/src/hmac/sha1.c
	../../../../sys/sdk/target/src/hmac/libhmac.c
	../../../../sys/sdk/target/src/sha1/libsha1.c
	../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	../../../../sys/sdk/target/src/libsnc/i64ops.c
	../../../../sys/sdk/target/src/libsnc/i64shr.c
	../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(vs0_sys_external_libcdlg_twitter PRIVATE "${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf")
# Sony linked with psp2ld --strip-unused: a section per SNC function, and --gc-sections
target_compile_definitions(vs0_sys_external_libcdlg_twitter PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_libcdlg_twitter PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=_Z13LxIntToStringi
	-Wl,--undefined=_Z17LxGetPathBasenamePKc
	-Wl,--undefined=_ZN12LxRefCounted6AddRefEv
	-Wl,--undefined=_ZN12LxRefCounted7ReleaseEv
	-Wl,--undefined=_ZN12TwWaitDialog13OnDialogEventEPvii
	-Wl,--undefined=_ZN14TwitterSession4InitEPN3paf6PluginE
	-Wl,--undefined=_ZN14TwitterSession4TermEv
	-Wl,--undefined=_ZN14TwitterSessionC1Ev
	-Wl,--undefined=_ZN14TwitterSessionD1Ev
	-Wl,--undefined=_ZN15LxMultipartForm11SetBoundaryERK8LxString
	-Wl,--undefined=_ZN16TwitterDialogApp18CheckAppPermissionEP9TwJobItemR8LxString
	-Wl,--undefined=_ZN16TwitterDialogApp18GrantAppPermissionEv
	-Wl,--undefined=_ZN17TwitterDialogBase17ShowConfirmDialogEPKwPFviPvES2_
	-Wl,--undefined=_ZN17TwitterDialogBase21OnNoBindConfirmClosedEiPv
	-Wl,--undefined=_ZN17TwitterDialogBase6OnLoadEPN3paf6PluginE
	-Wl,--undefined=_ZN17TwitterDialogBase6OnStopEv
	-Wl,--undefined=_ZN17TwitterDialogBase8OnUnloadEv
	-Wl,--undefined=_ZN19LxJobAbortCondition9IsAbortedEv
	-Wl,--undefined=_ZN19LxJobAbortConditionD1Ev
	-Wl,--undefined=_ZN19TwitterLoginSubPage10OnFinishedEv
	-Wl,--undefined=_ZN19TwitterLoginSubPage6LaunchEPN3paf2ui6WidgetE
	-Wl,--undefined=_ZN19TwitterLoginSubPage8OnFailedEi
	-Wl,--undefined=_ZN20LxTwitterOAuthClientC1ERK13LxOAuthConfigPKcS4_
	-Wl,--undefined=_ZN20LxTwitterOAuthClientD1Ev
	-Wl,--undefined=_ZN3paf3mapI8LxString9LxVariantNS_4lessIS1_EENS_9allocatorIS2_EEEixERKS1_
	-Wl,--undefined=_ZN3paf3mapI8LxStringS1_NS_4lessIS1_EENS_9allocatorIS1_EEEixERKS1_
	-Wl,--undefined=_ZN3paf4listI8LxStringNS_9allocatorIS1_EEED1Ev
	-Wl,--undefined=_ZN3paf5_TreeINS_12_Tmap_traitsI8LxString9LxVariantNS_4lessIS2_EEEEE4findERKS2_
	-Wl,--undefined=_ZN3paf5_TreeINS_12_Tmap_traitsI8LxStringS2_NS_4lessIS2_EEEEE4findERKS2_
	-Wl,--undefined=_ZN3paf5_TreeINS_12_Tmap_traitsI8LxStringS2_NS_4lessIS2_EEEEE5eraseERKS2_
	-Wl,--undefined=_ZN8LxString10AppendCharEc
	-Wl,--undefined=_ZN8LxStringaSERKS_
	-Wl,--undefined=_ZN9LxVariant9SetStringERK8LxString
	-Wl,--undefined=_ZN9LxVariant8CopyFromERKS_
	-Wl,--undefined=_ZN10LxRegistry8SetValueEiPKc
	-Wl,--undefined=_ZN10LxRegistry8GetValueEiPb
	-Wl,--undefined=_ZN10LxRegistry16WriteSystemParamEiPKc
	-Wl,--undefined=_ZN10LxRegistry15ReadSystemParamEi
	-Wl,--undefined=_ZN17LxAppEventMonitor4PollEv
	-Wl,--undefined=_Z14LxPostAppEventRK11LxEventData
	-Wl,--undefined=_ZN9TwInfobar4ShowEv
	-Wl,--undefined=_ZN9TweetPage17LaunchPhotoImportEv
	-Wl,--undefined=_ZN9TweetPage19HideAttachedPreviewEv
	-Wl,--undefined=_ZN9TweetPage8StartJobE10TweetJobIdPKc
	-Wl,--undefined=_ZN9TweetPage9SetParamsERK18TwitterDialogParam
	-Wl,--undefined=_ZN9TweetPage12UpdateLayoutEv
	-Wl,--undefined=_ZNK15LxMultipartForm14GetContentTypeER8LxString
	-Wl,--undefined=_ZN13LxHttpRequest22GetResponseContentTypeER8LxString
	-Wl,--undefined=sceHmacSha1BlockInit
	-Wl,--undefined=sceHmacSha1BlockUpdate
	-Wl,--undefined=sceHmacSha1BlockResult
	-Wl,--undefined=sceSha1BlockInit
	-Wl,--undefined=sceSha1BlockUpdate
	-Wl,--undefined=sceSha1BlockResult
	-Wl,--undefined=_sceHmacCommonDigest
	-Wl,--undefined=_sceHmacCommonBlockInit
	-Wl,--undefined=_sceHmacCommonBlockUpdate
	-Wl,--undefined=_sceHmacCommonBlockResult
)
# The SDK's libSceHmac and libSceSha1, which Sony built with GCC and without stack guards
set_source_files_properties(
	../../../../sys/sdk/target/src/hmac/sha1.c
	../../../../sys/sdk/target/src/hmac/libhmac.c
	../../../../sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
