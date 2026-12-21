/*
 * SCE PSP2 DevKit USB Driver - I/O Queue Callback Class
 *
 * Reconstructed from sce_psp2_usb.dll (v1.80.0.0)
 */

#include "internal.h"
#include "queue.tmh"

CMyQueue::~CMyQueue(
    VOID
    )
{
    m_Log->Release();
}

HRESULT
STDMETHODCALLTYPE
CMyQueue::QueryInterface(
    __in REFIID InterfaceId,
    __deref_out PVOID *Object
    )
{
    if (IsEqualIID(InterfaceId, __uuidof(IQueueCallbackCreate)))
    {
        *Object = QueryIQueueCallbackCreate();
        return S_OK;
    }
    else if (IsEqualIID(InterfaceId, __uuidof(IQueueCallbackIoStop)))
    {
        *Object = QueryIQueueCallbackIoStop();
        return S_OK;
    }
    else if (IsEqualIID(InterfaceId, __uuidof(IQueueCallbackWrite)))
    {
        *Object = QueryIQueueCallbackWrite();
        return S_OK;
    }
    else if (IsEqualIID(InterfaceId, __uuidof(IQueueCallbackRead)))
    {
        *Object = QueryIQueueCallbackRead();
        return S_OK;
    }
    else if (IsEqualIID(InterfaceId, __uuidof(IQueueCallbackDeviceIoControl)))
    {
        *Object = QueryIQueueCallbackDeviceIoControl();
        return S_OK;
    }
    else if (IsEqualIID(InterfaceId, __uuidof(IRequestCallbackRequestCompletion)))
    {
        *Object = QueryIRequestCallbackRequestCompletion();
        return S_OK;
    }
    else
    {
        return CUnknown::QueryInterface(InterfaceId, Object);
    }
}

HRESULT
CMyQueue::CreateInstance(
    __in PCMyDevice Device,
    __in PCLog Log,
    __out PCMyQueue *Queue
    )
{
    PCMyQueue queue;
    HRESULT hr;

    queue = new CMyQueue(Device, Log);

    if (NULL == queue)
    {
        return E_OUTOFMEMORY;
    }

    hr = queue->Initialize();

    if (SUCCEEDED(hr))
    {
        *Queue = queue;
    }
    else
    {
        queue->Release();
    }

    return hr;
}

HRESULT
CMyQueue::Initialize(
    VOID
    )
{
    IWDFIoQueue *fxQueue = NULL;
    HRESULT hr;

    {
        IUnknown *callback = QueryIUnknown();

        hr = m_Parent->GetFxDevice()->CreateIoQueue(
            callback,
            TRUE,
            WdfIoQueueDispatchParallel,
            TRUE,
            FALSE,
            &fxQueue
            );
        callback->Release();
    }

    if (SUCCEEDED(hr))
    {
        m_FxQueue = fxQueue;
        fxQueue->Release();
    }

    return hr;
}

VOID
CMyQueue::OnCompletion(
    __in IWDFIoRequest *pWdfRequest,
    __in IWDFIoTarget *pIoTarget,
    __in IWDFRequestCompletionParams *pParams,
    __in PVOID pContext
    )
{
    UNREFERENCED_PARAMETER(pIoTarget);
    UNREFERENCED_PARAMETER(pContext);

    HRESULT hrStatus = pParams->GetCompletionStatus();
    ULONG_PTR information = pParams->GetInformation();

    if (SUCCEEDED(hrStatus))
    {
        CHAR buf[16];

        switch (pWdfRequest->GetType())
        {
        case WdfRequestRead:
            m_ReadCount++;
            m_ReadBytes += information;
            sprintf_s(buf, sizeof(buf), "<- %05dbytes", information);
            m_Log->Write(buf);
            break;

        case WdfRequestWrite:
            m_WriteCount++;
            m_WriteBytes += information;
            sprintf_s(buf, sizeof(buf), "-> %05dbytes", information);
            m_Log->Write(buf);
            break;

        default:
            break;
        }
    }
    else
    {
        Trace(TRACE_LEVEL_WARNING,
              "%!FUNC! Request %p completed with %!HRESULT!",
              pWdfRequest,
              hrStatus);
    }

    pWdfRequest->CompleteWithInformation(hrStatus, information);
}

void
CMyQueue::ForwardFormattedRequest(
    __in IWDFIoRequest *pRequest,
    __in IWDFIoTarget *pIoTarget
    )
{
    IRequestCallbackRequestCompletion *pCompletionCallback = NULL;
    HRESULT hrQI = this->QueryInterface(IID_PPV_ARGS(&pCompletionCallback));
    WUDF_TEST_DRIVER_ASSERT(SUCCEEDED(hrQI) && (NULL != pCompletionCallback));

    pRequest->SetCompletionCallback(pCompletionCallback, NULL);

    pCompletionCallback->Release();
    pCompletionCallback = NULL;

    HRESULT hrSend = pRequest->Send(pIoTarget, 0, 0);

    if (FAILED(hrSend))
    {
        pRequest->CompleteWithInformation(hrSend, 0);
    }
}

void
CMyQueue::OnCreateFile(
    __in IWDFIoQueue * /* pWdfQueue */,
    __in IWDFIoRequest *pWdfRequest,
    __in IWDFFile * /* pWdfFileObject */
    )
{
    m_Parent->GetInputPipe()->AddRef();
    m_Parent->GetOutputPipe()->AddRef();

    pWdfRequest->Complete(S_OK);
}

void
CMyQueue::OnCleanupFile(
    __in IWDFFile *pFileObject
    )
{
    m_Parent->GetInputPipe()->CancelSentRequestsForFile(pFileObject);
    m_Parent->GetOutputPipe()->CancelSentRequestsForFile(pFileObject);

    m_Parent->GetInputPipe()->Release();
    m_Parent->GetOutputPipe()->Release();
}

void
CMyQueue::OnIoStop(
    __in IWDFIoQueue * /* pWdfQueue */,
    __in IWDFIoRequest *pWdfRequest,
    __in ULONG /* ActionFlags */
    )
{
    m_Log->Write("OnIoStop()");
    pWdfRequest->CancelSentRequest();
}

STDMETHODIMP_(void)
CMyQueue::OnDeviceIoControl(
    __in IWDFIoQueue * /* pWdfQueue */,
    __in IWDFIoRequest *pWdfRequest,
    __in ULONG ControlCode,
    __in SIZE_T /* InputBufferSizeInBytes */,
    __in SIZE_T /* OutputBufferSizeInBytes */
    )
{
    HRESULT hr;
    SIZE_T info = 0;

    switch (ControlCode)
    {
    case IOCTL_SCE_PSP2_USB_GET_STATUS:
    {
        IWDFMemory *pOutputMemory = NULL;
        SIZE_T bufSize = 0;

        pWdfRequest->GetOutputMemory(&pOutputMemory);
        if (NULL == pOutputMemory)
        {
            hr = E_NOTIMPL;
            break;
        }

        if (NULL == pOutputMemory->GetDataBuffer(&bufSize) || bufSize < 1)
        {
            hr = E_NOTIMPL;
            if (pOutputMemory)
            {
                pOutputMemory->Release();
            }
            break;
        }

        UCHAR status = (m_bReadReady ? SCE_PSP2_USB_STATUS_READ_READY : 0) |
                       ((m_Parent->GetProductId() != SCE_PSP2_USB_PRODUCT_ID_CP) ? SCE_PSP2_USB_STATUS_IS_TARGET : 0);

        hr = pOutputMemory->CopyFromBuffer(0, &status, 1);
        if (SUCCEEDED(hr))
        {
            info = 1;
        }

        if (pOutputMemory)
        {
            pOutputMemory->Release();
        }

        if (!m_bReadReady && m_ReadyCountdown > 0)
        {
            if (--m_ReadyCountdown == 0)
            {
                m_bReadReady = true;
            }
        }
        break;
    }

    case IOCTL_SCE_PSP2_USB_GET_LOG:
    {
        IWDFMemory *pOutputMemory = NULL;
        SIZE_T bufSize = 0;

        pWdfRequest->GetOutputMemory(&pOutputMemory);
        if (NULL == pOutputMemory)
        {
            hr = E_NOTIMPL;
            break;
        }

        if (NULL == pOutputMemory->GetDataBuffer(&bufSize) ||
            (INT)bufSize < (INT)sizeof(SCE_PSP2_USB_LOG_HEADER))
        {
            hr = E_NOTIMPL;
        }
        else
        {
            hr = pOutputMemory->CopyFromBuffer(0, (PVOID)m_Log->GetHeader(), sizeof(SCE_PSP2_USB_LOG_HEADER));
            if ((INT)bufSize < (INT)(sizeof(SCE_PSP2_USB_LOG_HEADER) + SCE_PSP2_USB_LOG_BUFFER_SIZE))
            {
                if (SUCCEEDED(hr))
                {
                    info = sizeof(SCE_PSP2_USB_LOG_HEADER);
                }
            }
            else if (SUCCEEDED(hr))
            {
                hr = pOutputMemory->CopyFromBuffer(
                    sizeof(SCE_PSP2_USB_LOG_HEADER),
                    (PVOID)m_Log->GetBuffer(),
                    SCE_PSP2_USB_LOG_BUFFER_SIZE
                    );
                info = SUCCEEDED(hr) ? (sizeof(SCE_PSP2_USB_LOG_HEADER) + SCE_PSP2_USB_LOG_BUFFER_SIZE) : 0;
            }
        }

        if (pOutputMemory)
        {
            pOutputMemory->Release();
        }
        break;
    }

    case IOCTL_SCE_PSP2_USB_GET_INFO:
    {
        IWDFMemory *pOutputMemory = NULL;

        pWdfRequest->GetOutputMemory(&pOutputMemory);
        if (NULL == pOutputMemory)
        {
            hr = E_NOTIMPL;
            break;
        }

        INT memSize = (INT)pOutputMemory->GetSize();
        if (memSize <= 0)
        {
            hr = E_NOTIMPL;
        }
        else
        {
            SCE_PSP2_USB_INFO drvInfo;
            memset(&drvInfo, 0, sizeof(drvInfo));
            drvInfo.Size = sizeof(drvInfo);
            drvInfo.Version.Value = SCE_PSP2_USB_DRIVER_VERSION;
            drvInfo.IsNotHighSpeed = (m_Parent->GetSpeed() != HighSpeed) ? 1 : 0;
            drvInfo.ReadCount = m_ReadCount;
            drvInfo.ReadBytes = m_ReadBytes;
            drvInfo.WriteCount = m_WriteCount;
            drvInfo.WriteBytes = m_WriteBytes;

            ULONG copySize = ((ULONG)memSize > sizeof(drvInfo)) ? sizeof(drvInfo) : (ULONG)memSize;
            hr = pOutputMemory->CopyFromBuffer(0, &drvInfo, copySize);
            if (SUCCEEDED(hr))
            {
                info = copySize;
            }
        }

        if (pOutputMemory)
        {
            pOutputMemory->Release();
        }
        break;
    }

    case IOCTL_SCE_PSP2_USB_RESET_IN_PIPE:
        hr = m_Parent->GetInputPipe()->Reset();
        break;

    case IOCTL_SCE_PSP2_USB_RESET_OUT_PIPE:
        hr = m_Parent->GetOutputPipe()->Reset();
        break;

    default:
        hr = HRESULT_FROM_WIN32(ERROR_INVALID_FUNCTION);
        break;
    }

    pWdfRequest->CompleteWithInformation(hr, info);
}

STDMETHODIMP_(void)
CMyQueue::OnWrite(
    __in IWDFIoQueue * /* pWdfQueue */,
    __in IWDFIoRequest *pWdfRequest,
    __in SIZE_T /* NumOfBytesToWrite */
    )
{
    HRESULT hr = S_OK;
    IWDFMemory *pInputMemory = NULL;
    IWDFUsbTargetPipe *pOutputPipe = m_Parent->GetOutputPipe();

    pWdfRequest->GetInputMemory(&pInputMemory);

    hr = pOutputPipe->FormatRequestForWrite(
        pWdfRequest,
        NULL,
        pInputMemory,
        NULL,
        NULL
        );

    if (FAILED(hr))
    {
        Trace(TRACE_LEVEL_ERROR,
              "%!FUNC! FormatRequestForWrite failed %!HRESULT!",
              hr);
        pWdfRequest->Complete(hr);
    }
    else
    {
        ForwardFormattedRequest(pWdfRequest, pOutputPipe);
    }

    SAFE_RELEASE(pInputMemory);
}

STDMETHODIMP_(void)
CMyQueue::OnRead(
    __in IWDFIoQueue * /* pWdfQueue */,
    __in IWDFIoRequest *pWdfRequest,
    __in SIZE_T /* NumOfBytesToRead */
    )
{
    if (!m_bReadReady)
    {
        Trace(TRACE_LEVEL_ERROR,
              "%!FUNC! Read rejected while input stopped");
        pWdfRequest->Complete(HRESULT_FROM_WIN32(ERROR_READ_FAULT));
        return;
    }

    HRESULT hr = S_OK;
    IWDFMemory *pOutputMemory = NULL;

    pWdfRequest->GetOutputMemory(&pOutputMemory);

    hr = m_Parent->GetInputPipe()->FormatRequestForRead(
        pWdfRequest,
        NULL,
        pOutputMemory,
        NULL,
        NULL
        );

    if (FAILED(hr))
    {
        Trace(TRACE_LEVEL_ERROR,
              "%!FUNC! FormatRequestForRead failed %!HRESULT!",
              hr);
        pWdfRequest->Complete(hr);
    }
    else
    {
        ForwardFormattedRequest(pWdfRequest, m_Parent->GetInputPipe());
    }

    SAFE_RELEASE(pOutputMemory);
}
