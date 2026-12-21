/*
 * SCE PSP2 DevKit USB Driver - COM Support Classes
 *
 * Reconstructed from sce_psp2_usb.dll (v1.80.0.0)
 */

#pragma once

typedef class CUnknown *PCUnknown;
typedef class CClassFactory *PCClassFactory;

class CUnknown : public IUnknown
{
private:
    LONG m_ReferenceCount;

protected:
    CUnknown(
        VOID
        );

    virtual
    ~CUnknown(
        VOID
        )
    {
    }

public:
    IUnknown *
    QueryIUnknown(
        VOID
        );

public:
    virtual
    ULONG
    STDMETHODCALLTYPE
    AddRef(
        VOID
        );

    virtual
    ULONG
    STDMETHODCALLTYPE
    Release(
        VOID
        );

    virtual
    HRESULT
    STDMETHODCALLTYPE
    QueryInterface(
        __in REFIID InterfaceId,
        __deref_out PVOID *Object
        );
};

class CClassFactory : public CUnknown, public IClassFactory
{
private:
    static LONG s_LockCount;
    PCLog m_Log;

public:
    CClassFactory(
        __in PCLog Log
        );

    virtual
    ~CClassFactory(
        VOID
        );

    IClassFactory *
    QueryIClassFactory(
        VOID
        );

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

    virtual
    HRESULT
    STDMETHODCALLTYPE
    CreateInstance(
        __in_opt IUnknown *OuterObject,
        __in REFIID InterfaceId,
        __out PVOID *Object
        );

    virtual
    HRESULT
    STDMETHODCALLTYPE
    LockServer(
        __in BOOL Lock
        );
};
