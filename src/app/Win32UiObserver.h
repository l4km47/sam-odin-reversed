#pragma once

#include "IOdinObserver.h"
#include <afxwin.h>

class Win32UiObserver : public odin::IOdinObserver {
public:
    explicit Win32UiObserver(HWND hMainWnd);

    void OnPortStart(int comPort, const std::wstring& message, uint64_t totalBytes) override;
    void OnPortProgress(int comPort, const std::wstring& partitionLabel, uint64_t bytesTransferred) override;
    void OnPortError(int comPort, odin::OdinErrorCode code, const std::wstring& message, int param1, int param2) override;
    void OnPortComplete(int comPort, const std::wstring& message) override;
    void OnPortEvent(int comPort, odin::OdinPortEvent eventCode, const std::wstring& message) override;
    void OnLogMessage(int comPort, const std::wstring& message) override;
    void OnAlert(const std::wstring& title, const std::wstring& message) override;

    static LRESULT SendUiNotification(HWND hWnd, int comPort, UINT msg, const wchar_t* text, int param1, int param2);

private:
    HWND m_hMainWnd{ nullptr };
};
