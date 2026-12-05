#pragma once

#include <cstdint>

namespace odin {

class ISerialTransport {
public:
    virtual ~ISerialTransport() = default;

    virtual bool OpenPort(int comPort) = 0;
    virtual bool ClosePort() = 0;
    virtual bool IsOpen() const = 0;
    virtual bool Write(const void* data, uint32_t len, uint32_t* outErr, bool delay5ms) = 0;
    virtual bool Read(void* data, uint32_t len, uint32_t* outBytesRead, bool delay10ms) = 0;
};

} // namespace odin
