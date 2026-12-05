#pragma once

#include "ISerialTransport.h"
#include <cstdint>
#include <string>
#include <windows.h>

namespace odin {

// Overlapped Win32 Serial / USB-CDC Port Driver implementing ISerialTransport
class WinSerialTransport : public ISerialTransport {
public:
    WinSerialTransport();
    ~WinSerialTransport() override;

    bool OpenPort(int comPort) override;
    bool ClosePort() override;
    bool IsOpen() const override;
    bool Write(const void* data, uint32_t len, uint32_t* outErr, bool delay5ms) override;
    bool Read(void* data, uint32_t len, uint32_t* outBytesRead, bool delay10ms) override;

protected:
    bool  InitEvents();
    bool  OpenFromConfigString(const std::wstring& configStr);
    bool  OpenDevice(const std::wstring& devPath, DWORD baud, BYTE parity, BYTE byteSize, BYTE stopBits);
    bool  CloseHandles();
    bool  WriteOverlapped(const void* data, DWORD len);
    DWORD ReadOverlapped(void* buffer, DWORD len);

private:
    HANDLE     m_hComm{ nullptr };
    DWORD      m_dwMaxReadChunk{ 0 };
    OVERLAPPED m_ovRead{};
    OVERLAPPED m_ovWrite{};
    OVERLAPPED m_ovWait{};
    bool       m_configureDcb{ true };
};

} // namespace odin
