/*
 * SCE PSP2 DevKit USB Driver - Thread-Safe Circular Debug Log
 *
 * Reconstructed from sce_psp2_usb.dll (v1.80.0.0)
 */

#include "internal.h"

CLog::CLog(
    VOID
    ) :
    m_Pos(0)
{
    LARGE_INTEGER freq;

    InitializeCriticalSection(&m_Lock);
    SecureZeroMemory(&m_Header, sizeof(m_Header));
    SecureZeroMemory(m_Buffer, sizeof(m_Buffer));
    m_Header.BufferSize = sizeof(m_Buffer);
    QueryPerformanceFrequency(&freq);
    m_Header.Frequency = freq;
}

CLog::~CLog(
    VOID
    )
{
    INT i = m_Pos + 1;

    for (;;)
    {
        while (m_Buffer[i] == '\0' && i < SCE_PSP2_USB_LOG_BUFFER_SIZE - 1)
        {
            i++;
        }
        if (i >= SCE_PSP2_USB_LOG_BUFFER_SIZE - 1)
        {
            break;
        }
        while (m_Buffer[i] != '\0')
        {
            i++;
        }
    }

    i = 0;
    for (;;)
    {
        while (m_Buffer[i] == '\0' && i < m_Pos - 1)
        {
            i++;
        }
        if (i >= m_Pos - 1)
        {
            break;
        }
        while (m_Buffer[i] != '\0')
        {
            i++;
        }
    }

    DeleteCriticalSection(&m_Lock);
}

VOID
CLog::Write(
    __in LPCSTR Message
    )
{
    LARGE_INTEGER counter;
    CHAR timestamp[18];

    QueryPerformanceCounter(&counter);
    sprintf_s(timestamp, sizeof(timestamp), "%016I64x:", counter.QuadPart);

    EnterCriticalSection(&m_Lock);
    Append(timestamp, 17);
    Append(Message, (INT)strlen(Message) + 1);
    LeaveCriticalSection(&m_Lock);
}

VOID
CLog::Append(
    __in_bcount(Length) const CHAR *Data,
    __in INT Length
    )
{
    while (Length > 0)
    {
        INT remain = (SCE_PSP2_USB_LOG_BUFFER_SIZE - 1) - m_Pos;
        INT chunk = (Length > remain) ? remain : Length;

        memcpy(&m_Buffer[m_Pos], Data, chunk);
        m_Pos += chunk;
        Data += chunk;
        Length -= chunk;

        if (m_Pos >= SCE_PSP2_USB_LOG_BUFFER_SIZE - 1)
        {
            m_Pos = 0;
        }
        m_Buffer[m_Pos] = '\0';
    }

    m_Header.WritePos = m_Pos;
}
