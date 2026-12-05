#pragma once

#include "Resource.h"
#include "Structures.h"

#include <afxcmn.h>
#include <afxwin.h>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

class COdin3Dlg : public CDialog {
public:
    enum { IDD = IDD_ODIN3_DIALOG };

    explicit COdin3Dlg(CWnd* pParent = nullptr);
    ~COdin3Dlg() override;

    static bool VerifyTarMd5File(const std::filesystem::path& filePath);

protected:
    void DoDataExchange(CDataExchange* pDX) override;
    BOOL OnInitDialog() override;
    BOOL PreTranslateMessage(MSG* pMsg) override;

    afx_msg void    OnSysCommand(UINT nID, LPARAM lParam);
    afx_msg void    OnPaint();
    afx_msg HCURSOR OnQueryDragIcon();
    afx_msg BOOL    OnDeviceChange(UINT nEventType, DWORD_PTR dwData);
    afx_msg void    OnDestroy();
    afx_msg void    OnTimer(UINT_PTR nIDEvent);
    afx_msg HBRUSH  OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);
    afx_msg void    OnSize(UINT nType, int cx, int cy);
    afx_msg void    OnDropFiles(HDROP hDropInfo);

    afx_msg void OnBnClickedStart();
    afx_msg void OnBnClickedReset();
    afx_msg void OnBnClickedPit();
    afx_msg void OnBnClickedAp();
    afx_msg void OnBnClickedCp();
    afx_msg void OnBnClickedCsc();
    afx_msg void OnBnClickedBl();
    afx_msg void OnBnClickedUserdata();
    afx_msg void OnBnClickedMassDl();
    afx_msg void OnBnClickedExit();
    afx_msg void OnBnClickedRebootDownload();
    afx_msg void OnTcnSelChangeTabInfo(NMHDR* pNMHDR, LRESULT* pResult);
    afx_msg void OnNmCustomDrawProgress2(NMHDR* pNMHDR, LRESULT* pResult);

    afx_msg LRESULT OnOdinPortStart(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnOdinPortComplete(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnOdinPortProgress(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnOdinPortError(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnOdinLogMessage(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnOdinPortEvent(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnOdinAutoStart(WPARAM wParam, LPARAM lParam);

    DECLARE_MESSAGE_MAP()

private:
    void CreateMassDownloadLabels();
    void CollectControlPointers();
    void LayoutInitialPortSlots();
    void InitializeControlFonts();
    void LoadIniSettings();
    void InitializeTabsAndWindowSize();
    void ShowActiveTab(int sel);
    void ResetPortSlotIndicators();
    void SetControlsBusy(bool bBusy);
    bool DecompressGzipInputs(odin::OdinDownloadConfig& config);
    void ApplySlotButtonPermissions();
    bool ValidateDroppedOrSelectedMd5(const wchar_t* filePath);
    void PumpMessagesForMs(DWORD durationMs);
    void HandleFileSlotBrowse(int editId, int checkId, const wchar_t* filter, const wchar_t* extHint);

private:
    HICON       m_hIcon{ nullptr };
    BOOL        m_bRePartition{ FALSE };
    BOOL        m_bAutoReboot{ TRUE };
    BOOL        m_bFResetTime{ TRUE };
    BOOL        m_bDeviceInfo{ FALSE };
    BOOL        m_bApChecked{ FALSE };
    BOOL        m_bCpChecked{ FALSE };
    BOOL        m_bCscChecked{ FALSE };
    BOOL        m_bBlChecked{ FALSE };
    BOOL        m_bUserdataChecked{ FALSE };
    BOOL        m_bIsDownloading{ FALSE };
    BOOL        m_bFlashLock{ FALSE };
    BOOL        m_bNandErase{ FALSE };
    BOOL        m_bRtnForSprint{ FALSE };
    BOOL        m_bDecompressData{ FALSE };
    BOOL        m_bStrictVerification{ FALSE };

    CWnd*       m_pStatusBoxes[8]{};
    CWnd*       m_pStatusTexts[8]{};
    CWnd*       m_pTimeLabels[80]{};
    CStatic     m_ctrlTimeLabels[80];
    CWnd*       m_pProgressBars[80]{};
    CWnd*       m_pPortLabels[80]{};
    CWnd*       m_pIdLabels[80]{};
    CStatic     m_ctrlIdLabels[80];

    CTabCtrl    m_tabInfo;
    ULONGLONG   m_startTickCount{ 0 };
    int32_t     m_nFactoryResetTime{ 1 };
    int32_t     m_nPacketSize{ 1048576 };
    HBITMAP     m_hStatusBitmaps[10]{};

    BOOL        m_bDefaultRePartition{ FALSE };
    BOOL        m_bDefaultAutoReboot{ TRUE };
    BOOL        m_bDefaultFResetTime{ TRUE };
    BOOL        m_bDefaultFlashLock{ FALSE };
    BOOL        m_bShowRtnForSprint{ FALSE };
    BOOL        m_bDefaultNandErase{ FALSE };

    BOOL        m_bEnableBl{ TRUE };
    BOOL        m_bEnableAp{ TRUE };
    BOOL        m_bEnableCp{ TRUE };
    BOOL        m_bEnableCsc{ TRUE };
    BOOL        m_bEnableUserdata{ TRUE };
    BOOL        m_bOptionEnable{ TRUE };

    int32_t     m_nRemainPorts{ 0 };
    int32_t     m_nTotalStartedPorts{ 0 };
    int         m_compactWidth{ 0 };
    int         m_expandedWidth{ 0 };
    bool        m_isMassDlExpanded{ false };
    HACCEL      m_hAccel{ nullptr };
    CStringW    m_strAutoStartCount;
    CBrush      m_tabBgBrush;

    std::vector<std::unique_ptr<CFont>> m_fonts;
};
