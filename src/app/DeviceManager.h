#pragma once

#include "Structures.h"
#include <afxwin.h>
#include <cstdint>
#include <map>
#include <vector>

class CDeviceManager {
public:
    static CDeviceManager* GetInstance();
    static void            DestroyInstance();

    CDeviceManager();
    ~CDeviceManager();

    int HandleDeviceChange(int eventType, const wchar_t* portName, int preferredSlot = -1);
    int StartAllDownloads(const odin::OdinDownloadConfig& config);
    int RebootAllToOdin();
    int CollectThreadResults(int* counts, int maxResult);
    int GetSlotForPort(int comPort) const;
    uint64_t GetOrSetSlotTotalBytes(int slotIndex, uint64_t newBytes = 0);
    int ScanRegistryPorts(int16_t timeoutSec);
    int GetActivePortCount() const;
    static bool IsSamsungModemPort(const wchar_t* portName);

    static UINT __cdecl DownloadThreadProc(LPVOID pParam);
    static UINT __cdecl RebootOdinThreadProc(LPVOID pParam);
    static UINT __cdecl WaitAllThreadsProc(LPVOID pParam);

private:
    std::vector<int>         m_slotPorts;
    std::vector<CWinThread*> m_workerThreads;
    std::vector<uint64_t>    m_slotTotalBytes;
    std::map<int, int>       m_portToSlot;
};
