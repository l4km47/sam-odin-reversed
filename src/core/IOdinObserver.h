#pragma once

#include "Structures.h"
#include <cstdint>
#include <string>

namespace odin {

class IOdinObserver {
public:
    virtual ~IOdinObserver() = default;

    virtual void OnPortStart(int comPort, const std::wstring& message, uint64_t totalBytes) = 0;
    virtual void OnPortProgress(int comPort, const std::wstring& partitionLabel, uint64_t bytesTransferred) = 0;
    virtual void OnPortError(int comPort, OdinErrorCode code, const std::wstring& message, int param1, int param2) = 0;
    virtual void OnPortComplete(int comPort, const std::wstring& message) = 0;
    virtual void OnPortEvent(int comPort, OdinPortEvent eventCode, const std::wstring& message) = 0;
    virtual void OnLogMessage(int comPort, const std::wstring& message) = 0;
    virtual void OnAlert(const std::wstring& title, const std::wstring& message) = 0;
};

class NullOdinObserver : public IOdinObserver {
public:
    void OnPortStart(int, const std::wstring&, uint64_t) override {}
    void OnPortProgress(int, const std::wstring&, uint64_t) override {}
    void OnPortError(int, OdinErrorCode, const std::wstring&, int, int) override {}
    void OnPortComplete(int, const std::wstring&) override {}
    void OnPortEvent(int, OdinPortEvent, const std::wstring&) override {}
    void OnLogMessage(int, const std::wstring&) override {}
    void OnAlert(const std::wstring&, const std::wstring&) override {}
};

} // namespace odin
