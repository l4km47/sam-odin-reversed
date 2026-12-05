#include "WinSerialTransport.h"

#include <algorithm>
#include <cwctype>

namespace odin {

WinSerialTransport::WinSerialTransport() = default;

WinSerialTransport::~WinSerialTransport() {
    CloseHandles();
}

bool WinSerialTransport::IsOpen() const {
    return m_hComm != nullptr && m_hComm != INVALID_HANDLE_VALUE;
}

bool WinSerialTransport::ClosePort() {
    return CloseHandles();
}

bool WinSerialTransport::InitEvents() {
    CloseHandles();

    m_ovRead = {};
    m_ovWrite = {};
    m_ovWait = {};

    m_ovRead.hEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!m_ovRead.hEvent) {
        return false;
    }

    m_ovWrite.hEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!m_ovWrite.hEvent) {
        CloseHandles();
        return false;
    }

    m_ovWait.hEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!m_ovWait.hEvent) {
        CloseHandles();
        return false;
    }

    return true;
}

bool WinSerialTransport::OpenPort(int comPort) {
    if (comPort <= 0) {
        return false;
    }

    constexpr int kMaxRetries = 70;
    const std::wstring configWide = L"\\\\.\\COM" + std::to_wstring(comPort) + L":115200,N,8,0";

    for (int attempt = 0; attempt <= kMaxRetries; ++attempt) {
        if (!InitEvents()) {
            return false;
        }
        if (OpenFromConfigString(configWide) && IsOpen()) {
            return true;
        }
        CloseHandles();
        ::Sleep(1000);
    }

    return false;
}

bool WinSerialTransport::OpenFromConfigString(const std::wstring& configStr) {
    std::wstring upper = configStr;
    for (wchar_t& ch : upper) {
        ch = static_cast<wchar_t>(std::towupper(ch));
    }

    // Device path starts with "\\.\COM..." (only strip trailing ":baud,..." after index 4)
    size_t colonPos = upper.find(L':');
    std::wstring devPath = (colonPos != std::wstring::npos) ? upper.substr(0, colonPos) : upper;
    return OpenDevice(devPath, 115200, NOPARITY, 8, ONESTOPBIT);
}

bool WinSerialTransport::OpenDevice(const std::wstring& devPath, DWORD baud, BYTE parity, BYTE byteSize, BYTE stopBits) {
    m_hComm = ::CreateFileW(
        devPath.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0,
        nullptr,
        OPEN_EXISTING,
        FILE_FLAG_OVERLAPPED,
        nullptr);

    if (m_hComm == INVALID_HANDLE_VALUE) {
        m_hComm = nullptr;
        return false;
    }

    if (!::SetCommMask(m_hComm, EV_RXCHAR) ||
        !::SetupComm(m_hComm, 4096, 4096) ||
        !::PurgeComm(m_hComm, PURGE_TXABORT | PURGE_RXABORT | PURGE_TXCLEAR | PURGE_RXCLEAR)) {
        CloseHandles();
        return false;
    }

    COMMTIMEOUTS timeouts{};
    if (!::SetCommTimeouts(m_hComm, &timeouts)) {
        CloseHandles();
        return false;
    }

    if (m_configureDcb) {
        DCB dcb{};
        dcb.DCBlength = sizeof(DCB);
        ::GetCommState(m_hComm, &dcb);
        dcb.BaudRate = baud;
        dcb.ByteSize = byteSize;
        dcb.Parity = parity;
        dcb.StopBits = stopBits;
        dcb.fDtrControl = DTR_CONTROL_ENABLE;
        dcb.fRtsControl = RTS_CONTROL_DISABLE;
        dcb.fBinary = TRUE;
        dcb.fParity = TRUE;
        ::SetCommState(m_hComm, &dcb);
    }

    ::Sleep(500);
    return true;
}

bool WinSerialTransport::CloseHandles() {
    bool hadHandle = IsOpen();
    if (IsOpen()) {
        ::CloseHandle(m_hComm);
        m_hComm = nullptr;
    }

    if (m_ovWrite.hEvent) {
        ::CloseHandle(m_ovWrite.hEvent);
        m_ovWrite.hEvent = nullptr;
    }
    if (m_ovRead.hEvent) {
        ::CloseHandle(m_ovRead.hEvent);
        m_ovRead.hEvent = nullptr;
    }
    if (m_ovWait.hEvent) {
        ::CloseHandle(m_ovWait.hEvent);
        m_ovWait.hEvent = nullptr;
    }

    m_ovWrite.Internal = 0;
    m_ovWrite.InternalHigh = 0;
    m_ovRead.Internal = 0;
    m_ovRead.InternalHigh = 0;
    m_ovWait.Internal = 0;
    m_ovWait.InternalHigh = 0;
    return hadHandle;
}

bool WinSerialTransport::Write(const void* data, uint32_t len, uint32_t* outErr, bool delay5ms) {
    if (!IsOpen()) {
        if (outErr) {
            *outErr = ERROR_INVALID_HANDLE;
        }
        return false;
    }
    if (WriteOverlapped(data, len)) {
        if (delay5ms) {
            ::Sleep(5);
        }
        return true;
    }
    if (outErr) {
        *outErr = ::GetLastError();
    }
    return false;
}

bool WinSerialTransport::Read(void* data, uint32_t len, uint32_t* outBytesRead, bool delay10ms) {
    if (!IsOpen()) {
        if (outBytesRead) {
            *outBytesRead = ERROR_INVALID_HANDLE;
        }
        return false;
    }

    DWORD evtMask = 0;
    DWORD totalRead = 0;
    DWORD remaining = len;
    uint8_t* dst = static_cast<uint8_t*>(data);

    ::ResetEvent(m_ovWait.hEvent);
    if (!::WaitCommEvent(m_hComm, &evtMask, &m_ovWait)) {
        DWORD err = ::GetLastError();
        if (err != ERROR_IO_PENDING) {
            if (outBytesRead) {
                *outBytesRead = err;
            }
            return false;
        }
        if (::WaitForSingleObject(m_ovWait.hEvent, 300000) != WAIT_OBJECT_0) {
            return false;
        }
        ::ResetEvent(m_ovWait.hEvent);
    }

    if ((evtMask & EV_RXCHAR) != 0) {
        DWORD chunk = 0;
        do {
            if (delay10ms) {
                ::Sleep(10);
            }
            chunk = ReadOverlapped(dst + totalRead, remaining);
            totalRead += chunk;
            remaining -= chunk;
        } while (remaining != 0 && chunk != 0);
    }

    DWORD lastErr = ::GetLastError();
    if (totalRead == 0 && lastErr == ERROR_ACCESS_DENIED) {
        if (outBytesRead) {
            *outBytesRead = lastErr;
        }
        return false;
    }

    if (outBytesRead) {
        *outBytesRead = totalRead;
    }
    return true;
}

bool WinSerialTransport::WriteOverlapped(const void* data, DWORD len) {
    DWORD errors = 0;
    COMSTAT stat{};
    DWORD bytesWritten = 0;

    ::ResetEvent(m_ovWrite.hEvent);
    if (::WriteFile(m_hComm, data, len, &bytesWritten, &m_ovWrite)) {
        return bytesWritten == len;
    }

    DWORD lastErr = ::GetLastError();
    if (lastErr == ERROR_IO_PENDING) {
        while (!::GetOverlappedResult(m_hComm, &m_ovWrite, &bytesWritten, TRUE)) {
            if (::GetLastError() != ERROR_IO_INCOMPLETE) {
                ::ClearCommError(m_hComm, &errors, &stat);
                return false;
            }
        }
        return bytesWritten == len;
    }

    if (lastErr != ERROR_ACCESS_DENIED) {
        ::ClearCommError(m_hComm, &errors, &stat);
    }
    return false;
}

DWORD WinSerialTransport::ReadOverlapped(void* buffer, DWORD len) {
    DWORD errors = 0;
    COMSTAT stat{};
    DWORD bytesRead = 0;

    ::ClearCommError(m_hComm, &errors, &stat);
    DWORD toRead = len;
    if (toRead == 0) {
        toRead = (m_dwMaxReadChunk >= stat.cbInQue) ? stat.cbInQue : m_dwMaxReadChunk;
    }

    ::ResetEvent(m_ovRead.hEvent);
    if (::ReadFile(m_hComm, buffer, toRead, &bytesRead, &m_ovRead)) {
        return bytesRead;
    }

    DWORD lastErr = ::GetLastError();
    if (lastErr == ERROR_IO_PENDING) {
        while (!::GetOverlappedResult(m_hComm, &m_ovRead, &bytesRead, TRUE)) {
            DWORD waitErr = ::GetLastError();
            if (waitErr != ERROR_IO_INCOMPLETE) {
                ::ClearCommError(m_hComm, &errors, &stat);
                ::SetLastError(waitErr);
                return 0;
            }
        }
        return bytesRead;
    }

    if (lastErr == ERROR_ACCESS_DENIED) {
        ::SetLastError(ERROR_ACCESS_DENIED);
    } else {
        ::ClearCommError(m_hComm, &errors, &stat);
        ::SetLastError(lastErr);
    }
    return 0;
}

} // namespace odin
