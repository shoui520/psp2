/*
 * SCE PSP2 DevKit USB Driver - Device Callback Class
 *
 * Reconstructed from sce_psp2_usb.dll (v1.80.0.0)
 */

#pragma once

class CMyDevice :
    public CUnknown,
    public IPnpCallbackHardware,
    public IPnpCallback,
    public IFileCallbackCleanup
{
private:
    IWDFDevice *m_FxDevice;
    PCMyQueue m_DefaultQueue;
    IWDFUsbTargetDevice *m_pIUsbTargetDevice;
    IWDFUsbInterface *m_pIUsbInterface;
    IWDFUsbTargetPipe *m_pIUsbInputPipe;
    IWDFUsbTargetPipe *m_pIUsbOutputPipe;
    IWDFIoTargetStateManagement *m_pIoTargetInputPipeStateMgmt;
    UCHAR m_Speed;
    USHORT m_idProduct;
    USHORT m_bcdDevice;
    PCLog m_Log;
    bool m_InputStopped;

private:
    CMyDevice(
        __in PCLog Log
        ) :
        m_FxDevice(NULL),
        m_DefaultQueue(NULL),
        m_pIUsbTargetDevice(NULL),
        m_pIUsbInterface(NULL),
        m_pIUsbInputPipe(NULL),
        m_pIUsbOutputPipe(NULL),
        m_pIoTargetInputPipeStateMgmt(NULL),
        m_Log(Log),
        m_InputStopped(false)
    {
        m_Log->AddRef();
    }

    virtual
    ~CMyDevice(
        VOID
        );

    HRESULT
    Initialize(
        __in IWDFDriver *FxDriver,
        __in IWDFDeviceInitialize *FxDeviceInit
        );

    HRESULT
    SendSetConfiguration(
        __in USHORT ConfigValue
        );

    HRESULT
    InitializeUsbIoTargets(
        VOID
        );

    VOID
    StopInput(
        VOID
        );

    VOID
    RestartInput(
        VOID
        );

    HRESULT
    CreateUsbIoTargets(
        VOID
        );

    HRESULT
    ConfigureUsbIoTargets(
        VOID
        );

public:
    static
    HRESULT
    CreateInstance(
        __in IWDFDriver *FxDriver,
        __in IWDFDeviceInitialize *FxDeviceInit,
        __in PCLog Log,
        __out PCMyDevice *Device
        );

    IWDFDevice *
    GetFxDevice(
        VOID
        )
    {
        return m_FxDevice;
    }

    IPnpCallbackHardware *
    QueryIPnpCallbackHardware(
        VOID
        )
    {
        AddRef();
        return static_cast<IPnpCallbackHardware *>(this);
    }

    IPnpCallback *
    QueryIPnpCallback(
        VOID
        )
    {
        AddRef();
        return static_cast<IPnpCallback *>(this);
    }

    IFileCallbackCleanup *
    QueryIFileCallbackCleanup(
        VOID
        )
    {
        AddRef();
        return static_cast<IFileCallbackCleanup *>(this);
    }

    HRESULT
    Configure(
        VOID
        );

    IWDFUsbTargetPipe *
    GetInputPipe(
        VOID
        )
    {
        return m_pIUsbInputPipe;
    }

    IWDFUsbTargetPipe *
    GetOutputPipe(
        VOID
        )
    {
        return m_pIUsbOutputPipe;
    }

    UCHAR
    GetSpeed(
        VOID
        ) const
    {
        return m_Speed;
    }

    USHORT
    GetProductId(
        VOID
        ) const
    {
        return m_idProduct;
    }

public:
    virtual
    ULONG
    STDMETHODCALLTYPE
    AddRef(
        VOID
        )
    {
        return __super::AddRef();
    }

    __drv_arg(this, __drv_freesMem(object))
    virtual
    ULONG
    STDMETHODCALLTYPE
    Release(
        VOID
        )
    {
        return __super::Release();
    }

    virtual
    HRESULT
    STDMETHODCALLTYPE
    QueryInterface(
        __in REFIID InterfaceId,
        __deref_out PVOID *Object
        );

    // IPnpCallbackHardware
    virtual
    HRESULT
    STDMETHODCALLTYPE
    OnPrepareHardware(
        __in IWDFDevice *FxDevice
        );

    virtual
    HRESULT
    STDMETHODCALLTYPE
    OnReleaseHardware(
        __in IWDFDevice *FxDevice
        );

    // IPnpCallback
    virtual
    HRESULT
    STDMETHODCALLTYPE
    OnD0Entry(
        __in IWDFDevice *pWdfDevice,
        __in WDF_POWER_DEVICE_STATE previousState
        );

    virtual
    HRESULT
    STDMETHODCALLTYPE
    OnD0Exit(
        __in IWDFDevice *pWdfDevice,
        __in WDF_POWER_DEVICE_STATE newState
        );

    virtual
    void
    STDMETHODCALLTYPE
    OnSurpriseRemoval(
        __in IWDFDevice *pWdfDevice
        );

    virtual
    HRESULT
    STDMETHODCALLTYPE
    OnQueryRemove(
        __in IWDFDevice *pWdfDevice
        );

    virtual
    HRESULT
    STDMETHODCALLTYPE
    OnQueryStop(
        __in IWDFDevice *pWdfDevice
        );

    // IFileCallbackCleanup
    virtual
    void
    STDMETHODCALLTYPE
    OnCleanupFile(
        __in IWDFFile *FxFile
        );
};
