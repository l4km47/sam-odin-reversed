#include <afxwin.h>
#include "Win32UiObserver.h"
#include "Resource.h"
#include "Win32Messages.h"

#include <cwchar>

Win32UiObserver::Win32UiObserver(HWND hMainWnd)
    : m_hMainWnd(hMainWnd) {
}

LRESULT Win32UiObserver::SendUiNotification(HWND hWnd, int comPort, UINT msg, const wchar_t* text, int param1, int param2) {
    if (!hWnd || !::IsWindow(hWnd)) {
        return 0;
    }
    OdinUiNotification note{};
    note.comPort = comPort;
    note.param1 = param1;
    note.param2 = param2;
    if (text) {
        wcsncpy_s(note.text, 130, text, _TRUNCATE);
    }
    return ::SendMessageW(hWnd, msg, reinterpret_cast<WPARAM>(&note), 0);
}

void Win32UiObserver::OnPortStart(int comPort, const std::wstring& message, uint64_t totalBytes) {
    SendUiNotification(
        m_hMainWnd,
        comPort,
        WM_ODIN_PORT_START,
        message.c_str(),
        static_cast<int>(totalBytes & 0xFFFFFFFFull),
        static_cast<int>(totalBytes >> 32));
}

void Win32UiObserver::OnPortProgress(int comPort, const std::wstring& partitionLabel, uint64_t bytesTransferred) {
    SendUiNotification(
        m_hMainWnd,
        comPort,
        WM_ODIN_PORT_PROGRESS,
        partitionLabel.c_str(),
        static_cast<int>(bytesTransferred & 0xFFFFFFFFull),
        static_cast<int>(bytesTransferred >> 32));
}

void Win32UiObserver::OnPortError(int comPort, odin::OdinErrorCode code, const std::wstring& message, int param1, int param2) {
    CStringW text;
    UINT resId = static_cast<UINT>(code);
    if (resId >= IDS_ERR_OPEN_COM && resId <= IDS_FAIL_WP) {
        if (!text.LoadStringW(resId)) {
            text = message.c_str();
        }
    } else {
        text = message.c_str();
    }
    SendUiNotification(m_hMainWnd, comPort, WM_ODIN_PORT_ERROR, text, param1, param2);
}

void Win32UiObserver::OnPortComplete(int comPort, const std::wstring& message) {
    SendUiNotification(m_hMainWnd, comPort, WM_ODIN_PORT_COMPLETE, message.c_str(), 0, 0);
}

void Win32UiObserver::OnPortEvent(int comPort, odin::OdinPortEvent eventCode, const std::wstring& message) {
    SendUiNotification(m_hMainWnd, comPort, WM_ODIN_PORT_EVENT, message.c_str(), static_cast<int>(eventCode), 0);
}

void Win32UiObserver::OnLogMessage(int comPort, const std::wstring& message) {
    SendUiNotification(m_hMainWnd, comPort, WM_ODIN_LOG_MESSAGE, message.c_str(), 0, 0);
}

void Win32UiObserver::OnAlert(const std::wstring& title, const std::wstring& message) {
    ::MessageBoxW(m_hMainWnd, message.c_str(), title.c_str(), MB_OK);
}
