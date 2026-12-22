# SceLibPspnetAdhoc (vs0:sys/external/pspnet_adhoc.suprx), built by Sony with SNC 3.57.
psp2_module(vs0_sys_external_pspnet_adhoc KIND user COMPILER snc SOURCES
	adhocctl.c
	adhoc_auth.c
	adhoc_auth_sys.c
	adhoc_auth_peer.c
	adhoc.c
	adhoc_pdp.c
	adhoc_ptp.c
	callout.c
	mbuf.c
	slpque.c
	spl.c
	r521.c
	thread.c
	../../../../../toolchains/libsnc/unwind_pr0.c
	../../../../../toolchains/libsnc/unwind_pr1.c
)
set_property(SOURCE adhoc_auth_sys.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=adhocAuthMbxCancel")
set_property(SOURCE adhoc_auth_peer.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=adhocAuthGcConfirm+adhocAuthGcDecrypt+adhocAuthGcDecryptBroadcast+adhocAuthGcFinish+adhocAuthGcRequest+adhocAuthGcResponse+adhocAuthGcSign+adhocAuthGcSignBroadcast+adhocAuthGcVerify+adhocAuthLock+adhocAuthPeerAdd+adhocAuthPeerFind+adhocAuthPeerRemove+adhocAuthPeerSetState+adhocAuthUnlock")
set_property(SOURCE adhoc.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=adhocSocketAnyBusy+adhocSocketFree+adhocSocketTableInit+adhocSocketTableTerm")
set_property(SOURCE adhoc_pdp.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=adhocPdpAttach+adhocPdpDetach+adhocPdpSetBufSize")
set_property(SOURCE adhoc_ptp.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=adhocPtpAttach+adhocPtpDetach+adhocPtpFlushBuffers+adhocPtpListenStart+adhocPtpLookup+adhocPtpSetBufSize+adhocPtpSetRexmt")
set_property(SOURCE thread.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=adhocThreadCleanup")
