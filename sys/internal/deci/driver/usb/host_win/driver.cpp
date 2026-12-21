/*
 * SCE PSP2 DevKit USB Driver - Driver Callback Class
 *
 * Reconstructed from sce_psp2_usb.dll (v1.80.0.0)
 */

#include "internal.h"
#include "driver.tmh"

CMyDriver::CMyDriver(
    __in PCLog Log
    ) :
    m_Log(Log)
{
    m_Log->AddRef();
}

CMyDriver::~CMyDriver(
    VOID
    )
{
    m_Log->Release();
}

HRESULT
CMyDriver::CreateInstance(
    __in PCLog Log,
    __out PCMyDriver *Driver
    )
{
    PCMyDriver driver;
    HRESULT hr;

    driver = new CMyDriver(Log);

    if (NULL == driver)
    {
        return E_OUTOFMEMORY;
    }

    hr = driver->Initialize();

    if (SUCCEEDED(hr))
    {
        *Driver = driver;
    }
    else
    {
        driver->Release();
    }

    return hr;
}

HRESULT
CMyDriver::Initialize(
    VOID
    )
{
    return S_OK;
}

HRESULT
CMyDriver::QueryInterface(
    __in REFIID InterfaceId,
    __deref_out PVOID *Interface
    )
{
    if (IsEqualIID(InterfaceId, __uuidof(IDriverEntry)))
    {
        *Interface = QueryIDriverEntry();
        return S_OK;
    }
    else
    {
        return CUnknown::QueryInterface(InterfaceId, Interface);
    }
}

HRESULT
CMyDriver::OnInitialize(
    __in IWDFDriver * /* FxWdfDriver */
    )
{
    m_Log->Write("OnInit()");
    return S_OK;
}

VOID
CMyDriver::OnDeinitialize(
    __in IWDFDriver * /* FxWdfDriver */
    )
{
    m_Log->Write("OnDeinit()");
}

HRESULT
CMyDriver::OnDeviceAdd(
    __in IWDFDriver *FxWdfDriver,
    __in IWDFDeviceInitialize *FxDeviceInit
    )
{
    m_Log->Write("OnDevAdd()");

    HRESULT hr;
    PCMyDevice device = NULL;

    hr = CMyDevice::CreateInstance(FxWdfDriver, FxDeviceInit, m_Log, &device);

    if (SUCCEEDED(hr))
    {
        hr = device->Configure();
    }
    else
    {
        Trace(
            TRACE_LEVEL_ERROR,
            "%!FUNC! Failed to create device instance %!HRESULT!",
            hr
            );
    }

    if (NULL != device)
    {
        device->Release();
    }

    return hr;
}
