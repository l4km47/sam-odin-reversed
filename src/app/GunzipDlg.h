#pragma once

#include <afxwin.h>
#include <afxcmn.h>
#include <atomic>
#include <filesystem>
#include "Resource.h"

class CGunzipDlg : public CDialog {
    DECLARE_DYNAMIC(CGunzipDlg)

public:
    enum { IDD = IDD_GUNZIP_DIALOG };

    explicit CGunzipDlg(CWnd* pParent = nullptr);
    ~CGunzipDlg() override;

    void SetPaths(std::filesystem::path inputPath, std::filesystem::path outputPath);

protected:
    void DoDataExchange(CDataExchange* pDX) override;
    BOOL OnInitDialog() override;
    void OnCancel() override;
    afx_msg void OnDestroy();

    afx_msg LRESULT OnGunzipControl(WPARAM wParam, LPARAM lParam);
    DECLARE_MESSAGE_MAP()

    static UINT __cdecl WorkerThreadProc(LPVOID pParam);

private:
    std::filesystem::path m_inputPath;
    std::filesystem::path m_outputPath;
    std::atomic<bool>     m_cancelFlag{ false };
    CWinThread*           m_pWorkerThread{ nullptr };
    CProgressCtrl         m_progressCtrl;
    CStringW              m_strStatusText;
};
