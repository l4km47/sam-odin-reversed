#include "DeviceManager.h"
#include "DownloadEngine.h"
#include "Win32Messages.h"
#include "Win32UiObserver.h"
#include "WinSerialTransport.h"

#include <cstdlib>
#include <ctime>
#include <cwchar>
#include <dbt.h>
#include <filesystem>
#include <memory>

namespace {

CDeviceManager* g_pDeviceManager = nullptr;

struct DownloadThreadContext {
    odin::OdinDownloadConfig config;
    HWND                     hMainWnd{ nullptr };
    int                      comPort{ 0 };
    std::filesystem::path    exePath;
};

struct WaitThreadsContext {
    HWND                hMainWnd{ nullptr };
    std::vector<HANDLE> handles;
};

std::filesystem::path GetCurrentModulePath() {
    wchar_t pathBuf[MAX_PATH]{};
    DWORD len = ::GetModuleFileNameW(nullptr, pathBuf, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        return std::filesystem::path(pathBuf);
    }
    return {};
}

int ParseComPortNumber(const wchar_t* portName) {
    if (!portName || ::_wcsnicmp(portName, L"COM", 3) != 0) {
        return -1;
    }
    int port = ::_wtoi(portName + 3);
    return (port > 0) ? port : -1;
}

} // namespace

CDeviceManager* CDeviceManager::GetInstance() {
    if (!g_pDeviceManager) {
        g_pDeviceManager = new CDeviceManager();
        std::atexit(&CDeviceManager::DestroyInstance);
    }
    return g_pDeviceManager;
}

void CDeviceManager::DestroyInstance() {
    if (g_pDeviceManager) {
        delete g_pDeviceManager;
        g_pDeviceManager = nullptr;
    }
}

CDeviceManager::CDeviceManager()
    : m_slotPorts(100, -1)
    , m_slotTotalBytes(100, 0) {
}

CDeviceManager::~CDeviceManager() {
    for (CWinThread* pThread : m_workerThreads) {
        if (pThread) {
            ::WaitForSingleObject(pThread->m_hThread, INFINITE);
            delete pThread;
        }
    }
    m_workerThreads.clear();
}

bool CDeviceManager::IsSamsungModemPort(const wchar_t* portName) {
    if (!portName) {
        return false;
    }
    HKEY hKey = nullptr;
    if (::RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return false;
    }

    wchar_t valueName[256]{};
    wchar_t data[64]{};
    DWORD index = 0;

    while (true) {
        DWORD nameLen = static_cast<DWORD>(sizeof(valueName) / sizeof(wchar_t));
        DWORD dataBytes = sizeof(data);
        LSTATUS st = ::RegEnumValueW(
            hKey, index++, valueName, &nameLen, nullptr, nullptr, reinterpret_cast<BYTE*>(data), &dataBytes);
        if (st == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (st == ERROR_SUCCESS && std::wcsstr(valueName, L"mdm") != nullptr) {
            if (std::wcscmp(portName, data) == 0) {
                ::RegCloseKey(hKey);
                return true;
            }
        }
    }

    ::RegCloseKey(hKey);
    return false;
}

int CDeviceManager::HandleDeviceChange(int eventType, const wchar_t* portName, int preferredSlot) {
    int comPort = ParseComPortNumber(portName);
    if (comPort <= 0) {
        return -1;
    }

    HWND hMainWnd = AfxGetMainWnd() ? AfxGetMainWnd()->GetSafeHwnd() : nullptr;

    if (eventType == DBT_DEVICEARRIVAL) {
        if (!IsSamsungModemPort(portName)) {
            return -1;
        }

        if (preferredSlot == -1) {
            for (size_t i = 0; i < m_slotPorts.size(); ++i) {
                if (m_slotPorts[i] == comPort) {
                    return 0;
                }
                if (m_slotPorts[i] == -1) {
                    m_slotPorts[i] = comPort;
                    if (m_portToSlot.find(comPort) == m_portToSlot.end()) {
                        m_portToSlot[comPort] = static_cast<int>(i);
                    }
                    Win32UiObserver::SendUiNotification(
                        hMainWnd, comPort, WM_ODIN_PORT_EVENT, L"Added!!", odin::ODIN_EVT_ADDED, 0);
                    return 0;
                }
            }
            return -1;
        }

        if (preferredSlot < 0 || static_cast<size_t>(preferredSlot) >= m_slotPorts.size()) {
            return -1;
        }
        m_slotPorts[static_cast<size_t>(preferredSlot)] = comPort;
        if (m_portToSlot.find(comPort) == m_portToSlot.end()) {
            m_portToSlot[comPort] = preferredSlot;
        }
        Win32UiObserver::SendUiNotification(
            hMainWnd, comPort, WM_ODIN_PORT_EVENT, L"Added!!", odin::ODIN_EVT_ADDED, 0);
        return 0;
    }

    if (eventType == DBT_DEVICEREMOVECOMPLETE) {
        auto it = m_portToSlot.find(comPort);
        if (it != m_portToSlot.end()) {
            m_slotPorts[static_cast<size_t>(it->second)] = -1;
            Win32UiObserver::SendUiNotification(
                hMainWnd, comPort, WM_ODIN_PORT_EVENT, L"Removed!!", odin::ODIN_EVT_REMOVED, 0);
        }
        return 0;
    }

    return -1;
}

int CDeviceManager::StartAllDownloads(const odin::OdinDownloadConfig& config) {
    HWND hMainWnd = AfxGetMainWnd() ? AfxGetMainWnd()->GetSafeHwnd() : nullptr;
    std::filesystem::path exePath = GetCurrentModulePath();

    for (size_t i = 0; i < m_slotPorts.size(); ++i) {
        int comPort = m_slotPorts[i];
        if (comPort == -1) {
            continue;
        }

        auto ctx = std::make_unique<DownloadThreadContext>();
        ctx->config = config;
        ctx->hMainWnd = hMainWnd;
        ctx->comPort = comPort;
        ctx->exePath = exePath;

        CWinThread* pThread = AfxBeginThread(
            &CDeviceManager::DownloadThreadProc,
            ctx.get(),
            THREAD_PRIORITY_NORMAL,
            0,
            CREATE_SUSPENDED,
            nullptr);

        if (pThread) {
            ctx.release(); // Owned by DownloadThreadProc
            pThread->m_bAutoDelete = FALSE;
            m_workerThreads.push_back(pThread);
        }
    }

    auto waitCtx = std::make_unique<WaitThreadsContext>();
    waitCtx->hMainWnd = hMainWnd;
    waitCtx->handles.reserve(m_workerThreads.size());
    for (CWinThread* pThread : m_workerThreads) {
        waitCtx->handles.push_back(pThread->m_hThread);
    }

    if (AfxBeginThread(&CDeviceManager::WaitAllThreadsProc, waitCtx.get(), THREAD_PRIORITY_NORMAL, 0, 0, nullptr)) {
        waitCtx.release(); // Owned by WaitAllThreadsProc
    }

    ::Sleep(100);

    for (CWinThread* pThread : m_workerThreads) {
        pThread->ResumeThread();
        ::Sleep(10);
    }

    return static_cast<int>(m_workerThreads.size());
}

int CDeviceManager::RebootAllToOdin() {
    int started = 0;
    for (int comPort : m_slotPorts) {
        if (comPort != -1) {
            if (AfxBeginThread(
                    &CDeviceManager::RebootOdinThreadProc,
                    reinterpret_cast<LPVOID>(static_cast<intptr_t>(comPort)),
                    THREAD_PRIORITY_NORMAL,
                    0,
                    0,
                    nullptr)) {
                ++started;
            }
        }
    }
    return started;
}

int CDeviceManager::CollectThreadResults(int* counts, int maxResult) {
    for (CWinThread* pThread : m_workerThreads) {
        if (!pThread) {
            continue;
        }
        ::WaitForSingleObject(pThread->m_hThread, INFINITE);
        DWORD exitCode = 1;
        ::GetExitCodeThread(pThread->m_hThread, &exitCode);
        if (counts && exitCode < static_cast<DWORD>(maxResult)) {
            ++counts[exitCode];
        }
        delete pThread;
    }
    m_workerThreads.clear();
    return 0;
}

int CDeviceManager::GetSlotForPort(int comPort) const {
    auto it = m_portToSlot.find(comPort);
    if (it != m_portToSlot.end()) {
        return it->second;
    }
    return 0;
}

uint64_t CDeviceManager::GetOrSetSlotTotalBytes(int slotIndex, uint64_t newBytes) {
    if (slotIndex < 0 || static_cast<size_t>(slotIndex) >= m_slotTotalBytes.size()) {
        return 0;
    }
    if (newBytes != 0) {
        m_slotTotalBytes[static_cast<size_t>(slotIndex)] = newBytes;
    }
    return m_slotTotalBytes[static_cast<size_t>(slotIndex)];
}

int CDeviceManager::ScanRegistryPorts(int16_t timeoutSec) {
    HKEY hKey = nullptr;
    if (::RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return -1;
    }

    const wchar_t* prefixes[4] = {
        L"\\Device\\ssudmdm",
        L"\\Device\\sscdmdm",
        L"\\Device\\ssaemdm",
        L"\\Device\\ssadmdm"
    };

    int addedCount = 0;
    int16_t remaining = timeoutSec;
    HWND hMainWnd = AfxGetMainWnd() ? AfxGetMainWnd()->GetSafeHwnd() : nullptr;

    do {
        __time64_t tStart = ::_time64(nullptr);
        DWORD index = 0;

        while (true) {
            wchar_t valueName[256]{};
            DWORD nameLen = static_cast<DWORD>(sizeof(valueName) / sizeof(wchar_t));
            wchar_t data[64]{};
            DWORD cbData = sizeof(data);
            LSTATUS st = ::RegEnumValueW(
                hKey, index++, valueName, &nameLen, nullptr, nullptr, reinterpret_cast<BYTE*>(data), &cbData);
            if (st == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (st != ERROR_SUCCESS) {
                continue;
            }

            bool matched = false;
            for (int p = 0; p < 4 && !matched; ++p) {
                size_t prefixLen = std::wcslen(prefixes[p]);
                if (::_wcsnicmp(valueName, prefixes[p], prefixLen) == 0) {
                    matched = true;
                    int comPort = ParseComPortNumber(data);
                    if (comPort <= 0) {
                        break;
                    }
                    for (size_t j = 0; j < m_slotPorts.size(); ++j) {
                        if (m_slotPorts[j] == comPort) {
                            ::RegCloseKey(hKey);
                            return 0;
                        }
                        if (m_slotPorts[j] == -1) {
                            m_slotPorts[j] = comPort;
                            if (m_portToSlot.find(comPort) == m_portToSlot.end()) {
                                m_portToSlot[comPort] = static_cast<int>(j);
                            }
                            Win32UiObserver::SendUiNotification(
                                hMainWnd, comPort, WM_ODIN_PORT_EVENT, L"Added!!", odin::ODIN_EVT_ADDED, 0);
                            ++addedCount;
                            break;
                        }
                    }
                }
            }
        }

        __time64_t tEnd = ::_time64(nullptr);
        remaining -= static_cast<int16_t>(::_difftime64(tEnd, tStart));

        if (timeoutSec == 1 || (timeoutSec != 0 && remaining <= 0)) {
            ::RegCloseKey(hKey);
            return addedCount;
        }
    } while (true);
}

int CDeviceManager::GetActivePortCount() const {
    int count = 0;
    for (int port : m_slotPorts) {
        if (port != -1) {
            ++count;
        }
    }
    return count;
}

UINT __cdecl CDeviceManager::DownloadThreadProc(LPVOID pParam) {
    std::unique_ptr<DownloadThreadContext> ctx(static_cast<DownloadThreadContext*>(pParam));
    if (!ctx) {
        return 1;
    }

    odin::WinSerialTransport transport;
    Win32UiObserver observer(ctx->hMainWnd);
    odin::DownloadEngine engine(transport, observer, ctx->comPort, ctx->exePath);
    engine.SetDownloadConfig(ctx->config);

    BOOL exitCode = engine.RunSequence() ? 0 : 1;
    return static_cast<UINT>(exitCode);
}

UINT __cdecl CDeviceManager::RebootOdinThreadProc(LPVOID pParam) {
    int comPort = static_cast<int>(reinterpret_cast<intptr_t>(pParam));
    HWND hMainWnd = AfxGetMainWnd() ? AfxGetMainWnd()->GetSafeHwnd() : nullptr;

    odin::WinSerialTransport transport;
    Win32UiObserver observer(hMainWnd);
    odin::DownloadEngine engine(transport, observer, 0, GetCurrentModulePath());
    BOOL exitCode = engine.SendRebootOdin(comPort) ? 0 : 1;
    return static_cast<UINT>(exitCode);
}

UINT __cdecl CDeviceManager::WaitAllThreadsProc(LPVOID pParam) {
    std::unique_ptr<WaitThreadsContext> ctx(static_cast<WaitThreadsContext*>(pParam));
    if (!ctx) {
        return 0;
    }

    size_t offset = 0;
    while (offset < ctx->handles.size()) {
        DWORD batch = static_cast<DWORD>(
            std::min<size_t>(ctx->handles.size() - offset, MAXIMUM_WAIT_OBJECTS));
        ::WaitForMultipleObjects(batch, ctx->handles.data() + offset, TRUE, INFINITE);
        offset += batch;
    }
    ::Sleep(10);

    Win32UiObserver::SendUiNotification(ctx->hMainWnd, -1, WM_ODIN_PORT_COMPLETE, nullptr, 0, 0);
    return 0;
}
