/*
 * SCE PSP2 DevKit USB Driver - I/O Queue Callback Class
 *
 * Reconstructed from sce_psp2_usb.dll (v1.80.0.0)
 */

#pragma once

class CMyQueue :
    public CUnknown,
    public IQueueCallbackCreate,
    public IQueueCallbackIoStop,
    public IQueueCallbackRead,
    public IQueueCallbackWrite,
    public IQueueCallbackDeviceIoControl,
    public IRequestCallbackRequestCompletion
{
private:
    IWDFIoQueue *m_FxQueue;
    PCMyDevice m_Parent;
    PCLog m_Log;
    bool m_bReadReady;
    LONG m_ReadyCountdown;
    ULONGLONG m_ReadCount;
    ULONGLONG m_ReadBytes;
    ULONGLONG m_WriteCount;
    ULONGLONG m_WriteBytes;

    HRESULT
    Initialize(
        VOID
        );

    void
    ForwardFormattedRequest(
        __in IWDFIoRequest *pRequest,
        __in IWDFIoTarget *pIoTarget
        );

public:
    CMyQueue(
        __in PCMyDevice Device,
        __in PCLog Log
        ) :
        m_FxQueue(NULL),
        m_Parent(Device),
        m_Log(Log),
        m_bReadReady(true),
        m_ReadyCountdown(0),
        m_ReadCount(0),
        m_ReadBytes(0),
        m_WriteCount(0),
        m_WriteBytes(0)
    {
        m_Log->AddRef();
    }

    virtual
    ~CMyQueue(
        VOID
        );

    static
    HRESULT
    CreateInstance(
        __in PCMyDevice Device,
        __in PCLog Log,
        __out PCMyQueue *Queue
        );

    VOID
    SetReadReady(
        __in bool Ready
        )
    {
        m_bReadReady = Ready;
    }

    VOID
    SetReadyCountdown(
        __in LONG Countdown
        )
    {
        m_ReadyCountdown = Countdown;
    }

    IQueueCallbackCreate *
    QueryIQueueCallbackCreate(
        VOID
        )
    {
        AddRef();
        return static_cast<IQueueCallbackCreate *>(this);
    }

    IQueueCallbackIoStop *
    QueryIQueueCallbackIoStop(
        VOID
        )
    {
        AddRef();
        return static_cast<IQueueCallbackIoStop *>(this);
    }

    IQueueCallbackWrite *
    QueryIQueueCallbackWrite(
        VOID
        )
    {
        AddRef();
        return static_cast<IQueueCallbackWrite *>(this);
    }

    IQueueCallbackRead *
    QueryIQueueCallbackRead(
        VOID
        )
    {
        AddRef();
        return static_cast<IQueueCallbackRead *>(this);
    }

    IQueueCallbackDeviceIoControl *
    QueryIQueueCallbackDeviceIoControl(
        VOID
        )
    {
        AddRef();
        return static_cast<IQueueCallbackDeviceIoControl *>(this);
    }

    IRequestCallbackRequestCompletion *
    QueryIRequestCallbackRequestCompletion(
        VOID
        )
    {
        AddRef();
        return static_cast<IRequestCallbackRequestCompletion *>(this);
    }

    STDMETHOD_(ULONG, AddRef)(VOID) { return CUnknown::AddRef(); }

    __drv_arg(this, __drv_freesMem(object))
    STDMETHOD_(ULONG, Release)(VOID) { return CUnknown::Release(); }

    STDMETHOD_(HRESULT, QueryInterface)(
        __in REFIID InterfaceId,
        __deref_out PVOID *Object
        );

    void
    OnCleanupFile(
        __in IWDFFile *pFileObject
        );

    // IQueueCallbackCreate
    STDMETHOD_(void, OnCreateFile)(
        __in IWDFIoQueue *pWdfQueue,
        __in IWDFIoRequest *pWdfRequest,
        __in IWDFFile *pWdfFileObject
        );

    // IQueueCallbackIoStop
    STDMETHOD_(void, OnIoStop)(
        __in IWDFIoQueue *pWdfQueue,
        __in IWDFIoRequest *pWdfRequest,
        __in ULONG ActionFlags
        );

    // IQueueCallbackDeviceIoControl
    STDMETHOD_(void, OnDeviceIoControl)(
        __in IWDFIoQueue *pWdfQueue,
        __in IWDFIoRequest *pWdfRequest,
        __in ULONG ControlCode,
        __in SIZE_T InputBufferSizeInBytes,
        __in SIZE_T OutputBufferSizeInBytes
        );

    // IQueueCallbackWrite
    STDMETHOD_(void, OnWrite)(
        __in IWDFIoQueue *pWdfQueue,
        __in IWDFIoRequest *pWdfRequest,
        __in SIZE_T NumOfBytesToWrite
        );

    // IQueueCallbackRead
    STDMETHOD_(void, OnRead)(
        __in IWDFIoQueue *pWdfQueue,
        __in IWDFIoRequest *pWdfRequest,
        __in SIZE_T NumOfBytesToRead
        );

    // IRequestCallbackRequestCompletion
    STDMETHOD_(void, OnCompletion)(
        __in IWDFIoRequest *pWdfRequest,
        __in IWDFIoTarget *pIoTarget,
        __in IWDFRequestCompletionParams *pParams,
        __in PVOID pContext
        );
};
