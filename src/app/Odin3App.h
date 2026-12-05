#pragma once

#include <afxwin.h>
#include "Resource.h"

constexpr UINT IDM_ABOUTBOX = 0x0010;

class CAboutDlg : public CDialog {
public:
    enum { IDD = IDD_ABOUTBOX };

    CAboutDlg();
    ~CAboutDlg() override = default;

protected:
    void DoDataExchange(CDataExchange* pDX) override;
    afx_msg void OnBnClickedOpenSourceLicenses();
    DECLARE_MESSAGE_MAP()
};

class COdin3App : public CWinApp {
public:
    COdin3App();
    ~COdin3App() override = default;

    BOOL InitInstance() override;
    static void UpdateWindowTitleAndName();

protected:
    DECLARE_MESSAGE_MAP()
};

extern COdin3App theApp;
