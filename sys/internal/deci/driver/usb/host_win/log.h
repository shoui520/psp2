/*
 * SCE PSP2 DevKit USB Driver - Thread-Safe Circular Debug Log
 *
 * Reconstructed from sce_psp2_usb.dll (v1.80.0.0)
 */

#pragma once

class CLog : public CUnknown
{
private:
    CRITICAL_SECTION m_Lock;
    SCE_PSP2_USB_LOG_HEADER m_Header;
    CHAR m_Buffer[SCE_PSP2_USB_LOG_BUFFER_SIZE];
    INT m_Pos;

    VOID
    Append(
        __in_bcount(Length) const CHAR *Data,
        __in INT Length
        );

public:
    CLog(
        VOID
        );

    virtual
    ~CLog(
        VOID
        );

    VOID
    Write(
        __in LPCSTR Message
        );

    const SCE_PSP2_USB_LOG_HEADER *
    GetHeader(
        VOID
        ) const
    {
        return &m_Header;
    }

    const CHAR *
    GetBuffer(
        VOID
        ) const
    {
        return m_Buffer;
    }
};
