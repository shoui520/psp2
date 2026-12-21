/*
 * SCE PSP2 DevKit USB Driver - COM Support Classes
 *
 * Reconstructed from sce_psp2_usb.dll (v1.80.0.0)
 */

#include "internal.h"
#include "comsup.tmh"

CUnknown::CUnknown(
    VOID
    ) :
    m_ReferenceCount(1)
{
}

ULONG
STDMETHODCALLTYPE
CUnknown::Release(
    VOID
    )
{
    ULONG count = InterlockedDecrement(&m_ReferenceCount);

    if (count == 0)
    {
        delete this;
    }
    return count;
}

HRESULT
STDMETHODCALLTYPE
CUnknown::QueryInterface(
    __in REFIID InterfaceId,
    __deref_out PVOID *Object
    )
{
    if (IsEqualIID(InterfaceId, __uuidof(IUnknown)))
    {
        *Object = QueryIUnknown();
        return S_OK;
    }
    else
    {
        *Object = NULL;
        return E_NOINTERFACE;
    }
}

IUnknown *
CUnknown::QueryIUnknown(
    VOID
    )
{
    AddRef();
    return static_cast<IUnknown *>(this);
}

ULONG
STDMETHODCALLTYPE
CUnknown::AddRef(
    VOID
    )
{
    return InterlockedIncrement(&m_ReferenceCount);
}

LONG CClassFactory::s_LockCount = 0;

CClassFactory::CClassFactory(
    __in PCLog Log
    ) :
    m_Log(Log)
{
    m_Log->AddRef();
}

CClassFactory::~CClassFactory(
    VOID
    )
{
    m_Log->Release();
}

IClassFactory *
CClassFactory::QueryIClassFactory(
    VOID
    )
{
    AddRef();
    return static_cast<IClassFactory *>(this);
}

HRESULT
CClassFactory::QueryInterface(
    __in REFIID InterfaceId,
    __deref_out PVOID *Object
    )
{
    if (IsEqualIID(InterfaceId, __uuidof(IClassFactory)))
    {
        *Object = QueryIClassFactory();
        return S_OK;
    }
    else
    {
        return CUnknown::QueryInterface(InterfaceId, Object);
    }
}

HRESULT
STDMETHODCALLTYPE
CClassFactory::CreateInstance(
    __in_opt IUnknown * /* OuterObject */,
    __in REFIID InterfaceId,
    __out PVOID *Object
    )
{
    HRESULT hr;
    PCMyDriver driver;

    *Object = NULL;

    hr = CMyDriver::CreateInstance(m_Log, &driver);

    if (SUCCEEDED(hr))
    {
        hr = driver->QueryInterface(InterfaceId, Object);
        driver->Release();
    }

    return hr;
}

HRESULT
STDMETHODCALLTYPE
CClassFactory::LockServer(
    __in BOOL Lock
    )
{
    if (Lock)
    {
        InterlockedIncrement(&s_LockCount);
    }
    else
    {
        InterlockedDecrement(&s_LockCount);
    }
    return S_OK;
}
