enable_language(CXX)

psp2_module(vs0_sys_external_libsceavplayer KIND user COMPILER snc SOURCES
	avplayer_api.cpp
	avplayer_demux.cpp
	avplayer_controller.cpp
	avplayer_statemachine.cpp
	avplayer_mp4_source.cpp
	avplayer_codec.cpp
	avplayer_fifo.cpp
	avplayer_decoder.cpp
	../../../../sdk/target/src/libsnc/i64ops.c
	../../../../sdk/target/src/libsnc/i64shr.c
	../../../../sdk/target/src/libsnc/i32ops.c
	../../../../sdk/target/src/libsnc/aeabi_div0.c
	../../../../sdk/target/src/libsnc/unwind_pr0.c
	../../../../sdk/target/src/libsnc/unwind_pr1.c
	../../../../sdk/target/src/libsnc/unwind_pr2.c
)
set_source_files_properties(
	../../../../sdk/target/src/libsnc/i64ops.c
	../../../../sdk/target/src/libsnc/i64shr.c
	../../../../sdk/target/src/libsnc/i32ops.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_libsceavplayer PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=__i64_shift_right_1bit
	-Wl,--undefined=__modsi3
	-Wl,--undefined=__aeabi_unwind_cpp_pr2
	-Wl,--undefined=_ZN8AvAuFifo12isEmptyReadyEv
	-Wl,--undefined=_ZN12AvOutputFifo5isLowEv
	-Wl,--undefined=_ZN13AvCoreDecoder13flushInputAUsEv
	-Wl,--undefined=_ZN13AvCoreDecoder21getDiscardInformationEx
	-Wl,--undefined=_ZN13AvCoreDecoder16setDiscardTargetEy
	-Wl,--undefined=_ZN13AvCoreDecoder23flushTillNextSyncSampleEv
	-Wl,--undefined=_ZN11AvCoreDemux14getStreamCountEv
	-Wl,--undefined=_ZN11AvCoreDemux10setLoopingEh
	-Wl,--undefined=_ZN11AvCoreDemux21getEnabledStreamCountEv
	-Wl,--undefined=_ZN12AvController15setSourceFilterEP14AvSourceFilter
	-Wl,--undefined=_ZN12AvControllerD1Ev
	-Wl,--undefined=_ZN12AvControllerD2Ev
	-Wl,--undefined=_Z17avFlowMgrDispatchP12AvControllerP7AvEventiPv
	-Wl,--undefined=avPlayerResetController
	-Wl,--undefined=avPlayerSourceOpA
	-Wl,--undefined=avPlayerSourceOpB
	-Wl,--undefined=avPlayerSourceOpC
)
