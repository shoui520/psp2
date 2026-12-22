# SceNetCtl (vs0:sys/external/libnetctl.suprx), built by Sony with SNC 3.57.
psp2_module(vs0_sys_external_libnetctl KIND user COMPILER snc SOURCES
	netctl.c
	adhoc_auth.c
	adhoc_auth_sys.c
	adhoc_auth_peer.c
	scan.c
	netctl_ipc.c
	adhoc_info.c
	upnp.c
	upnp_desc.c
	upnp_http.c
	upnp_xml.c
	../../../../../toolchains/libsnc/unwind_pr0.c
	../../../../../toolchains/libsnc/unwind_pr1.c
)
set_property(SOURCE adhoc_auth.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=netCtlAdhocAuthStopLockInit+netCtlAdhocAuthStopLockTerm")
set_property(SOURCE adhoc_auth_sys.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=netCtlAdhocAuthMbxCancel")
set_property(SOURCE adhoc_auth_peer.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=netCtlAdhocAuthGcConfirm+netCtlAdhocAuthGcFinish+netCtlAdhocAuthGcRequest+netCtlAdhocAuthGcResponse+netCtlAdhocAuthGcSign+netCtlAdhocAuthGcSignBroadcast+netCtlAdhocAuthGcVerify+netCtlAdhocAuthLock+netCtlAdhocAuthPeerAdd+netCtlAdhocAuthPeerFind+netCtlAdhocAuthPeerRemove+netCtlAdhocAuthUnlock")
set_property(SOURCE upnp.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=SceNetCtl_68C081D1+netCtlUpnpAbort+netCtlUpnpInit+netCtlUpnpReadLine+netCtlUpnpSoapInit+netCtlUpnpTerm")
