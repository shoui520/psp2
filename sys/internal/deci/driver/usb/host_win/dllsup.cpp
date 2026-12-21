/*
 * SCE PSP2 DevKit USB Driver - DLL Entry Point and COM Factory Export
 *
 * Reconstructed from sce_psp2_usb.dll (v1.80.0.0)
 */

#include "internal.h"
#include "dllsup.tmh"

BOOL
WINAPI
DllMain(
    HINSTANCE ModuleHandle,
    DWORD Reason,
    PVOID /* Reserved */
    )
{
    UNREFERENCED_PARAMETER(ModuleHandle);

    switch (Reason)
    {
    case DLL_PROCESS_ATTACH:
        WPP_INIT_TRACING(MYDRIVER_TRACING_ID);
        break;

    case DLL_PROCESS_DETACH:
        WPP_CLEANUP();
        break;

    default:
        break;
    }

    return TRUE;
}

HRESULT
STDAPICALLTYPE
DllGetClassObject(
    __in REFCLSID ClassId,
    __in REFIID InterfaceId,
    __deref_out LPVOID *Interface
    )
{
    PCLog log;
    PCClassFactory factory;
    HRESULT hr = S_OK;
    const GUID clsid = MYDRIVER_CLASS_ID;

    *Interface = NULL;

    if (IsEqualCLSID(ClassId, clsid) == false)
    {
        Trace(
            TRACE_LEVEL_ERROR,
            L"ERROR: Called to create instance of unrecognized class (%!GUID!)",
            &ClassId
            );

        return CLASS_E_CLASSNOTAVAILABLE;
    }

    log = new CLog();
    if (NULL == log)
    {
        return E_OUTOFMEMORY;
    }

    factory = new CClassFactory(log);
    log->Release();

    if (NULL == factory)
    {
        return E_OUTOFMEMORY;
    }

    hr = factory->QueryInterface(InterfaceId, Interface);
    factory->Release();

    return hr;
}
