/*
 * SCE PSP2 DevKit USB Driver - Device Callback Class
 *
 * Reconstructed from sce_psp2_usb.dll (v1.80.0.0)
 */

#include "internal.h"
#include "initguid.h"
#include "usb_hw.h"
#include "device.tmh"

CMyDevice::~CMyDevice(
    VOID
    )
{
    SAFE_RELEASE(m_pIoTargetInputPipeStateMgmt);
    m_Log->Release();
}

HRESULT
CMyDevice::CreateInstance(
    __in IWDFDriver *FxDriver,
    __in IWDFDeviceInitialize *FxDeviceInit,
    __in PCLog Log,
    __out PCMyDevice *Device
    )
{
    PCMyDevice device;
    HRESULT hr;

    device = new CMyDevice(Log);

    if (NULL == device)
    {
        return E_OUTOFMEMORY;
    }

    hr = device->Initialize(FxDriver, FxDeviceInit);

    if (SUCCEEDED(hr))
    {
        *Device = device;
    }
    else
    {
        device->Release();
    }

    return hr;
}

HRESULT
CMyDevice::Initialize(
    __in IWDFDriver *FxDriver,
    __in IWDFDeviceInitialize *FxDeviceInit
    )
{
    IWDFDevice *fxDevice = NULL;
    HRESULT hr = S_OK;

    FxDeviceInit->SetLockingConstraint(WdfDeviceLevel);

    {
        IUnknown *callback = this->QueryIUnknown();

        hr = FxDriver->CreateDevice(FxDeviceInit, callback, &fxDevice);

        callback->Release();
    }

    if (SUCCEEDED(hr))
    {
        m_FxDevice = fxDevice;
        fxDevice->Release();
    }

    return hr;
}

HRESULT
CMyDevice::Configure(
    VOID
    )
{
    HRESULT hr;

    hr = CMyQueue::CreateInstance(this, m_Log, &m_DefaultQueue);

    if (FAILED(hr))
    {
        return hr;
    }

    m_DefaultQueue->Release();

    hr = m_FxDevice->CreateDeviceInterface(&GUID_DEVINTERFACE_SCE_PSP2_USB,
                                           NULL);

    return hr;
}

HRESULT
CMyDevice::QueryInterface(
    __in REFIID InterfaceId,
    __deref_out PVOID *Object
    )
{
    if (IsEqualIID(InterfaceId, __uuidof(IPnpCallbackHardware)))
    {
        *Object = QueryIPnpCallbackHardware();
        return S_OK;
    }
    else if (IsEqualIID(InterfaceId, __uuidof(IPnpCallback)))
    {
        *Object = QueryIPnpCallback();
        return S_OK;
    }
    else if (IsEqualIID(InterfaceId, __uuidof(IFileCallbackCleanup)))
    {
        *Object = QueryIFileCallbackCleanup();
        return S_OK;
    }
    else
    {
        return CUnknown::QueryInterface(InterfaceId, Object);
    }
}

HRESULT
CMyDevice::SendSetConfiguration(
    __in USHORT ConfigValue
    )
{
    IWDFIoRequest *pWdfRequest = NULL;
    IWDFRequestCompletionParams *pCompletionParams = NULL;
    HRESULT hr;

    hr = m_FxDevice->CreateRequest(NULL, NULL, &pWdfRequest);
    if (SUCCEEDED(hr))
    {
        WINUSB_CONTROL_SETUP_PACKET setupPacket;

        WINUSB_CONTROL_SETUP_PACKET_INIT(
            &setupPacket,
            BmRequestHostToDevice,
            BmRequestToDevice,
            USB_REQUEST_SET_CONFIGURATION,
            ConfigValue,
            0
            );

        hr = m_pIUsbTargetDevice->FormatRequestForControlTransfer(
            pWdfRequest,
            &setupPacket.WinUsb,
            NULL,
            NULL
            );

        if (SUCCEEDED(hr))
        {
            hr = pWdfRequest->Send(
                m_pIUsbTargetDevice,
                WDF_REQUEST_SEND_OPTION_SYNCHRONOUS,
                0
                );

            if (SUCCEEDED(hr))
            {
                pWdfRequest->GetCompletionParams(&pCompletionParams);
                hr = pCompletionParams->GetCompletionStatus();
            }
        }
    }

    SAFE_RELEASE(pCompletionParams);
    pWdfRequest->DeleteWdfObject();
    SAFE_RELEASE(pWdfRequest);

    return hr;
}

HRESULT
CMyDevice::InitializeUsbIoTargets(
    VOID
    )
{
    HRESULT hr = S_OK;

    if (NULL == m_pIUsbTargetDevice)
    {
        hr = CreateUsbIoTargets();
        if (FAILED(hr))
        {
            Trace(TRACE_LEVEL_ERROR,
                  "%!FUNC! CreateUsbIoTargets failed %!HRESULT!",
                  hr);
        }
        else
        {
            hr = ConfigureUsbIoTargets();
            if (FAILED(hr))
            {
                Trace(TRACE_LEVEL_ERROR,
                      "%!FUNC! ConfigureUsbIoTargets failed %!HRESULT!",
                      hr);
            }
        }
    }

    return hr;
}

VOID
CMyDevice::StopInput(
    VOID
    )
{
    if (m_InputStopped)
    {
        m_Log->Write("StopInput(do nothing)");
        return;
    }

    m_Log->Write("StopInput");

    if (NULL == m_pIoTargetInputPipeStateMgmt)
    {
        Trace(TRACE_LEVEL_ERROR,
              "%!FUNC! m_pIoTargetInputPipeStateMgmt is NULL");
        return;
    }

    m_DefaultQueue->SetReadReady(false);

    HRESULT hr = m_pIoTargetInputPipeStateMgmt->Stop(WdfIoTargetCancelSentIo);
    if (FAILED(hr))
    {
        Trace(TRACE_LEVEL_ERROR,
              "%!FUNC! Failed to stop input pipe %!HRESULT!",
              hr);
    }

    m_InputStopped = true;
}

VOID
CMyDevice::RestartInput(
    VOID
    )
{
    if (m_InputStopped)
    {
        if (m_idProduct == SCE_PSP2_USB_PRODUCT_ID_CP &&
            m_bcdDevice < SCE_PSP2_USB_BCD_DEVICE_MIN)
        {
            if (FAILED(SendSetConfiguration(0)))
            {
                Trace(TRACE_LEVEL_ERROR,
                      "%!FUNC! SendSetConfiguration(0) failed");
            }
            if (FAILED(SendSetConfiguration(1)))
            {
                Trace(TRACE_LEVEL_ERROR,
                      "%!FUNC! SendSetConfiguration(1) failed");
            }
        }

        m_Log->Write("RestartInput");

        if (NULL == m_pIoTargetInputPipeStateMgmt)
        {
            Trace(TRACE_LEVEL_ERROR,
                  "%!FUNC! m_pIoTargetInputPipeStateMgmt is NULL");
            return;
        }

        HRESULT hr = m_pIoTargetInputPipeStateMgmt->Start();
        if (FAILED(hr))
        {
            Trace(TRACE_LEVEL_ERROR,
                  "%!FUNC! Failed to start input pipe %!HRESULT!",
                  hr);
        }

        m_DefaultQueue->SetReadyCountdown(2);
        m_InputStopped = false;
    }
    else
    {
        m_Log->Write("RestartInput(do nothing)");
    }
}

HRESULT
CMyDevice::OnPrepareHardware(
    __in IWDFDevice * /* FxDevice */
    )
{
    m_Log->Write("PrepareH/W()");

    PWSTR deviceName = NULL;
    DWORD deviceNameCch = 0;
    HRESULT hr;

    hr = m_FxDevice->RetrieveDeviceName(NULL, &deviceNameCch);
    if (SUCCEEDED(hr))
    {
        deviceName = new WCHAR[deviceNameCch];
        hr = m_FxDevice->RetrieveDeviceName(deviceName, &deviceNameCch);
        if (FAILED(hr))
        {
            Trace(TRACE_LEVEL_ERROR,
                  "%!FUNC! Cannot get device name");
        }
        delete[] deviceName;
    }
    else
    {
        Trace(TRACE_LEVEL_ERROR,
              "%!FUNC! Cannot get device name length");
    }

    return InitializeUsbIoTargets();
}

HRESULT
CMyDevice::OnReleaseHardware(
    __in IWDFDevice * /* FxDevice */
    )
{
    m_Log->Write("ReleaseH/W()");

    if (m_pIUsbTargetDevice)
    {
        m_pIUsbTargetDevice->DeleteWdfObject();
        m_pIUsbTargetDevice = NULL;
    }

    return S_OK;
}

HRESULT
CMyDevice::CreateUsbIoTargets(
    VOID
    )
{
    HRESULT hr;
    IWDFUsbTargetFactory *pIUsbTargetFactory = NULL;

    hr = m_FxDevice->QueryInterface(IID_PPV_ARGS(&pIUsbTargetFactory));
    if (FAILED(hr))
    {
        Trace(TRACE_LEVEL_ERROR,
              "%!FUNC! Cannot get usb target factory %!HRESULT!",
              hr);
        return hr;
    }

    IWDFUsbTargetDevice *pIUsbTargetDevice = NULL;
    hr = pIUsbTargetFactory->CreateUsbTargetDevice(&pIUsbTargetDevice);
    if (FAILED(hr))
    {
        Trace(TRACE_LEVEL_ERROR,
              "%!FUNC! Unable to create USB Device I/O Target %!HRESULT!",
              hr);
        SAFE_RELEASE(pIUsbTargetFactory);
        return hr;
    }

    m_pIUsbTargetDevice = pIUsbTargetDevice;
    pIUsbTargetDevice->Release();

    IWDFUsbInterface *pIUsbInterface = NULL;
    hr = pIUsbTargetDevice->RetrieveUsbInterface(0, &pIUsbInterface);
    if (FAILED(hr))
    {
        Trace(TRACE_LEVEL_ERROR,
              "%!FUNC! Unable to retrieve USB interface %!HRESULT!",
              hr);
        SAFE_RELEASE(pIUsbTargetFactory);
        return hr;
    }

    m_pIUsbInterface = pIUsbInterface;
    pIUsbInterface->Release();

    IWDFUsbTargetPipe *pIUsbPipe = NULL;
    UCHAR NumEndPoints = pIUsbInterface->GetNumEndPoints();

    for (UCHAR PipeIndex = 0; PipeIndex < NumEndPoints; PipeIndex++)
    {
        hr = pIUsbInterface->RetrieveUsbPipeObject(PipeIndex, &pIUsbPipe);
        if (FAILED(hr))
        {
            Trace(TRACE_LEVEL_ERROR,
                  "%!FUNC! Unable to retrieve USB Pipe %!HRESULT!",
                  hr);
            SAFE_RELEASE(pIUsbTargetFactory);
            return hr;
        }

        if (pIUsbPipe->IsInEndPoint() && (UsbdPipeTypeBulk == pIUsbPipe->GetType()))
        {
            m_pIUsbInputPipe = pIUsbPipe;

            WUDF_TEST_DRIVER_ASSERT(NULL == m_pIoTargetInputPipeStateMgmt);
            HRESULT hrQI = pIUsbPipe->QueryInterface(IID_PPV_ARGS(&m_pIoTargetInputPipeStateMgmt));
            if (FAILED(hrQI))
            {
                Trace(TRACE_LEVEL_ERROR,
                      "%!FUNC! Failed to QI IWDFIoTargetStateManagement %!HRESULT!",
                      hrQI);
                m_pIoTargetInputPipeStateMgmt = NULL;
            }
        }
        else if (pIUsbPipe->IsOutEndPoint() && (UsbdPipeTypeBulk == pIUsbPipe->GetType()))
        {
            m_pIUsbOutputPipe = pIUsbPipe;
        }
        else
        {
            pIUsbPipe->DeleteWdfObject();
        }

        SAFE_RELEASE(pIUsbPipe);
    }

    if (NULL == m_pIUsbInputPipe || NULL == m_pIUsbOutputPipe)
    {
        Trace(TRACE_LEVEL_ERROR,
              "%!FUNC! Input or output pipe not found");
        SAFE_RELEASE(pIUsbTargetFactory);
        return E_UNEXPECTED;
    }

    {
        USB_DEVICE_DESCRIPTOR desc;
        ULONG descLen = sizeof(desc);

        hr = pIUsbTargetDevice->RetrieveDescriptor(
            USB_DEVICE_DESCRIPTOR_TYPE,
            0,
            0,
            &descLen,
            &desc
            );
        if (FAILED(hr))
        {
            Trace(TRACE_LEVEL_ERROR,
                  "%!FUNC! Unable to retrieve device descriptor %!HRESULT!",
                  hr);
            SAFE_RELEASE(pIUsbTargetFactory);
            return hr;
        }

        m_idProduct = desc.idProduct;
        m_bcdDevice = desc.bcdDevice;
    }

    SAFE_RELEASE(pIUsbTargetFactory);
    return hr;
}

HRESULT
CMyDevice::ConfigureUsbIoTargets(
    VOID
    )
{
    HRESULT hr;
    ULONG length = sizeof(UCHAR);
    UCHAR enable;

    hr = m_pIUsbTargetDevice->RetrieveDeviceInformation(
        DEVICE_SPEED,
        &length,
        &m_Speed
        );
    if (FAILED(hr))
    {
        TraceEvents(TRACE_LEVEL_ERROR,
                    TEST_TRACE_DEVICE,
                    "%!FUNC! Cannot get usb device speed information %!HRESULT!",
                    hr);
        return hr;
    }

    TraceEvents(TRACE_LEVEL_INFORMATION,
                TEST_TRACE_DEVICE,
                "%!FUNC! Speed - %x\n",
                m_Speed);

    m_Log->Write((m_Speed == HighSpeed) ? "Speed:HS" : "Speed:**FS**");

#if 0
    TraceEvents(TRACE_LEVEL_ERROR,
                TEST_TRACE_DEVICE,
                "%!FUNC! Reserved message slot %!HRESULT!",
                hr);
#endif

    enable = TRUE;
    hr = m_pIUsbOutputPipe->SetPipePolicy(
        SHORT_PACKET_TERMINATE,
        sizeof(enable),
        &enable
        );
    if (FAILED(hr))
    {
        TraceEvents(TRACE_LEVEL_ERROR,
                    TEST_TRACE_DEVICE,
                    "%!FUNC! Unable to set SHORT_PACKET_TERMINATE policy %!HRESULT!",
                    hr);
    }

    return hr;
}

HRESULT
CMyDevice::OnD0Entry(
    __in IWDFDevice * /* pWdfDevice */,
    __in WDF_POWER_DEVICE_STATE /* previousState */
    )
{
    m_Log->Write("D0Entry()");
    RestartInput();
    return S_OK;
}

HRESULT
CMyDevice::OnD0Exit(
    __in IWDFDevice * /* pWdfDevice */,
    __in WDF_POWER_DEVICE_STATE /* newState */
    )
{
    m_Log->Write("D0Exit()");
    StopInput();
    return S_OK;
}

void
CMyDevice::OnSurpriseRemoval(
    __in IWDFDevice * /* pWdfDevice */
    )
{
    m_Log->Write("OnSupRemv()");
}

HRESULT
CMyDevice::OnQueryRemove(
    __in IWDFDevice * /* pWdfDevice */
    )
{
    m_Log->Write("OnQueRemv()");
    StopInput();
    return S_OK;
}

HRESULT
CMyDevice::OnQueryStop(
    __in IWDFDevice * /* pWdfDevice */
    )
{
    m_Log->Write("OnQueStop()");
    return S_OK;
}

void
CMyDevice::OnCleanupFile(
    __in IWDFFile *FxFile
    )
{
    m_DefaultQueue->OnCleanupFile(FxFile);
}
