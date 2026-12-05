#include "Odin3Dlg.h"
#include "DeviceManager.h"
#include "DownloadEngine.h"
#include "GunzipDlg.h"
#include "Odin3App.h"
#include "Win32Messages.h"
#include "Win32UiObserver.h"

#include <afxdlgs.h>
#include <afxmt.h>
#include <cstring>
#include <dbt.h>

namespace {

std::filesystem::path ResolveIniPath() {
    wchar_t exeBuf[MAX_PATH]{};
    DWORD len = ::GetModuleFileNameW(nullptr, exeBuf, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        std::filesystem::path besideExe = std::filesystem::path(exeBuf).parent_path() / L"Odin3.ini";
        if (::GetFileAttributesW(besideExe.c_str()) != INVALID_FILE_ATTRIBUTES) {
            return besideExe;
        }
    }
    return std::filesystem::path(L".\\Odin3.ini");
}

} // namespace

BEGIN_MESSAGE_MAP(COdin3Dlg, CDialog)
    ON_WM_SYSCOMMAND()
    ON_WM_PAINT()
    ON_WM_QUERYDRAGICON()
    ON_WM_DEVICECHANGE()
    ON_WM_DESTROY()
    ON_WM_TIMER()
    ON_WM_CTLCOLOR()
    ON_WM_SIZE()
    ON_WM_DROPFILES()

    ON_BN_CLICKED(IDC_BTN_START, &COdin3Dlg::OnBnClickedStart)
    ON_BN_CLICKED(IDC_BTN_RESET, &COdin3Dlg::OnBnClickedReset)
    ON_BN_CLICKED(IDC_BTN_PIT, &COdin3Dlg::OnBnClickedPit)
    ON_BN_CLICKED(IDC_BTN_AP, &COdin3Dlg::OnBnClickedAp)
    ON_BN_CLICKED(IDC_BTN_CP, &COdin3Dlg::OnBnClickedCp)
    ON_BN_CLICKED(IDC_BTN_CSC, &COdin3Dlg::OnBnClickedCsc)
    ON_BN_CLICKED(IDC_BTN_BL, &COdin3Dlg::OnBnClickedBl)
    ON_BN_CLICKED(IDC_BTN_USERDATA, &COdin3Dlg::OnBnClickedUserdata)
    ON_BN_CLICKED(IDC_BTN_MASS_DL, &COdin3Dlg::OnBnClickedMassDl)
    ON_BN_CLICKED(IDC_BTN_EXIT, &COdin3Dlg::OnBnClickedExit)
    ON_BN_CLICKED(IDC_CHK_REBOOT_DOWNLOAD, &COdin3Dlg::OnBnClickedRebootDownload)

    ON_NOTIFY(NM_CUSTOMDRAW, 1102, &COdin3Dlg::OnNmCustomDrawProgress2)
    ON_NOTIFY(TCN_SELCHANGE, IDC_TAB_INFO, &COdin3Dlg::OnTcnSelChangeTabInfo)

    ON_MESSAGE(WM_ODIN_PORT_START, &COdin3Dlg::OnOdinPortStart)
    ON_MESSAGE(WM_ODIN_PORT_COMPLETE, &COdin3Dlg::OnOdinPortComplete)
    ON_MESSAGE(WM_ODIN_PORT_PROGRESS, &COdin3Dlg::OnOdinPortProgress)
    ON_MESSAGE(WM_ODIN_PORT_ERROR, &COdin3Dlg::OnOdinPortError)
    ON_MESSAGE(WM_ODIN_LOG_MESSAGE, &COdin3Dlg::OnOdinLogMessage)
    ON_MESSAGE(WM_ODIN_PORT_EVENT, &COdin3Dlg::OnOdinPortEvent)
    ON_MESSAGE(WM_ODIN_AUTOSTART, &COdin3Dlg::OnOdinAutoStart)
END_MESSAGE_MAP()

COdin3Dlg::COdin3Dlg(CWnd* pParent)
    : CDialog(COdin3Dlg::IDD, pParent)
    , m_strAutoStartCount(L"-") {
    m_hIcon = AfxGetApp()->LoadIconW(IDR_MAINFRAME);
    m_tabBgBrush.CreateSolidBrush(::GetSysColor(COLOR_WINDOW));

    const UINT orderedBmps[10] = { 139, 130, 131, 138, 132, 133, 134, 135, 136, 139 };
    HINSTANCE hRes = AfxGetResourceHandle();
    for (int i = 0; i < 10; ++i) {
        m_hStatusBitmaps[i] = ::LoadBitmapW(hRes, MAKEINTRESOURCEW(orderedBmps[i]));
    }
}

COdin3Dlg::~COdin3Dlg() {
    for (int i = 9; i >= 0; --i) {
        if (m_hStatusBitmaps[i]) {
            ::DeleteObject(m_hStatusBitmaps[i]);
            m_hStatusBitmaps[i] = nullptr;
        }
    }
}

void COdin3Dlg::DoDataExchange(CDataExchange* pDX) {
    CDialog::DoDataExchange(pDX);
    DDX_Check(pDX, IDC_CHK_RE_PARTITION, m_bRePartition);
    DDX_Check(pDX, IDC_CHK_AUTO_REBOOT, m_bAutoReboot);
    DDX_Check(pDX, IDC_CHK_F_RESET_TIME, m_bFResetTime);
    DDX_Check(pDX, IDC_CHK_DEVICE_INFO, m_bDeviceInfo);
    DDX_Check(pDX, IDC_CHK_AP, m_bApChecked);
    DDX_Check(pDX, IDC_CHK_CP, m_bCpChecked);
    DDX_Check(pDX, IDC_CHK_CSC, m_bCscChecked);
    DDX_Check(pDX, IDC_CHK_BL, m_bBlChecked);
    DDX_Check(pDX, IDC_CHK_USERDATA, m_bUserdataChecked);
    DDX_Check(pDX, IDC_CHK_FLASH_LOCK, m_bFlashLock);
    DDX_Check(pDX, IDC_CHK_NAND_ERASE, m_bNandErase);
    DDX_Check(pDX, IDC_CHK_RTN_FOR_SPRINT, m_bRtnForSprint);
    DDX_Check(pDX, IDC_CHK_DECOMPRESS_DATA, m_bDecompressData);
    DDX_CBString(pDX, IDC_EDIT_AUTO_START, m_strAutoStartCount);
    DDX_Control(pDX, IDC_TAB_INFO, m_tabInfo);
}

BOOL COdin3Dlg::OnInitDialog() {
    CDialog::OnInitDialog();

    CMenu* pSysMenu = GetSystemMenu(FALSE);
    if (pSysMenu) {
        CStringW strAboutMenu;
        if (strAboutMenu.LoadStringW(IDS_ABOUTBOX) && !strAboutMenu.IsEmpty()) {
            pSysMenu->AppendMenuW(MF_SEPARATOR);
            pSysMenu->AppendMenuW(MF_STRING, IDM_ABOUTBOX, strAboutMenu);
        }
    }

    SetIcon(m_hIcon, TRUE);
    SetIcon(m_hIcon, FALSE);

    m_hAccel = ::LoadAcceleratorsW(AfxGetInstanceHandle(), MAKEINTRESOURCEW(IDR_ACCELERATOR));

    COdin3App::UpdateWindowTitleAndName();
    CreateMassDownloadLabels();
    CollectControlPointers();
    LayoutInitialPortSlots();
    InitializeControlFonts();

    if (auto* pCombo = reinterpret_cast<CComboBox*>(GetDlgItem(IDC_EDIT_AUTO_START))) {
        pCombo->ResetContent();
        pCombo->AddString(L"-");
        for (int n = 1; n <= 8; ++n) {
            CStringW item;
            item.Format(L"%d", n);
            pCombo->AddString(item);
        }
        pCombo->SetCurSel(0);
    }

    InitializeTabsAndWindowSize();
    ResetPortSlotIndicators();

    // Ensure SysTabControl32 and outer port frame stay below interior controls,
    // and text overlays stay above bitmaps
    m_tabInfo.SetWindowPos(&CWnd::wndBottom, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (CWnd* pPortFrame = GetDlgItem(IDC_STATIC_PORT_FRAME)) {
        pPortFrame->SetWindowPos(&CWnd::wndBottom, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    for (int i = 0; i < 8; ++i) {
        if (m_pStatusTexts[i]) {
            m_pStatusTexts[i]->BringWindowToTop();
        }
    }
    for (int j = 0; j < 80; ++j) {
        if (m_pIdLabels[j]) {
            m_pIdLabels[j]->BringWindowToTop();
        }
        if (m_pTimeLabels[j]) {
            m_pTimeLabels[j]->BringWindowToTop();
        }
    }

    CDeviceManager::GetInstance()->ScanRegistryPorts(1);
    DragAcceptFiles(TRUE);

    if (CWnd* pBlBtn = GetDlgItem(IDC_BTN_BL)) {
        pBlBtn->SetFocus();
    }
    return FALSE;
}

void COdin3Dlg::OnSysCommand(UINT nID, LPARAM lParam) {
    if ((nID & 0xFFF0u) == IDM_ABOUTBOX) {
        CAboutDlg dlgAbout;
        dlgAbout.DoModal();
    } else {
        CDialog::OnSysCommand(nID, lParam);
    }
}

void COdin3Dlg::OnPaint() {
    if (IsIconic()) {
        CPaintDC dc(this);
        SendMessageW(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);
        int cxIcon = ::GetSystemMetrics(SM_CXICON);
        int cyIcon = ::GetSystemMetrics(SM_CYICON);
        CRect rect;
        GetClientRect(&rect);
        int x = (rect.Width() - cxIcon + 1) / 2;
        int y = (rect.Height() - cyIcon + 1) / 2;
        dc.DrawIcon(x, y, m_hIcon);
    } else {
        CDialog::OnPaint();
    }
}

HCURSOR COdin3Dlg::OnQueryDragIcon() {
    return static_cast<HCURSOR>(m_hIcon);
}

BOOL COdin3Dlg::PreTranslateMessage(MSG* pMsg) {
    if (pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_ESCAPE) {
        return TRUE;
    }
    if (pMsg->message >= WM_KEYFIRST && pMsg->message <= WM_KEYLAST && m_hAccel) {
        if (::TranslateAcceleratorW(m_hWnd, m_hAccel, pMsg)) {
            return TRUE;
        }
    }
    return CDialog::PreTranslateMessage(pMsg);
}

BOOL COdin3Dlg::OnDeviceChange(UINT nEventType, DWORD_PTR dwData) {
    if (nEventType != DBT_DEVICEARRIVAL && nEventType != DBT_DEVICEREMOVECOMPLETE) {
        return TRUE;
    }
    auto* hdr = reinterpret_cast<DEV_BROADCAST_HDR*>(dwData);
    if (!hdr || hdr->dbch_devicetype != DBT_DEVTYP_PORT) {
        return TRUE;
    }
    if (nEventType == DBT_DEVICEARRIVAL && m_bIsDownloading) {
        return TRUE;
    }
    auto* portInfo = reinterpret_cast<DEV_BROADCAST_PORT_W*>(dwData);
    CDeviceManager::GetInstance()->HandleDeviceChange(static_cast<int>(nEventType), portInfo->dbcp_name, -1);
    return TRUE;
}

void COdin3Dlg::OnDestroy() {
    CDialog::OnDestroy();
}

void COdin3Dlg::OnBnClickedStart() {
    UpdateData(TRUE);

    odin::OdinDownloadConfig config{};
    config.rePartition = (m_bRePartition != FALSE);
    config.autoReboot = (m_bAutoReboot != FALSE);
    config.fResetTime = (m_bFResetTime != FALSE);
    config.deviceInfoOnly = (m_bDeviceInfo != FALSE);
    config.rtnForSprint = (m_bRtnForSprint != FALSE);
    config.decompressData = (m_bDecompressData != FALSE);
    config.nandErase = (m_bNandErase != FALSE);
    config.eraseAll = config.rePartition;
    config.strictVerification = (m_bStrictVerification != FALSE);

    config.enableSlot[odin::SLOT_AP] = (m_bApChecked != FALSE);
    config.enableSlot[odin::SLOT_CP] = (m_bCpChecked != FALSE);
    config.enableSlot[odin::SLOT_CSC] = (m_bCscChecked != FALSE);
    config.enableSlot[odin::SLOT_BL] = (m_bBlChecked != FALSE);
    config.enableSlot[odin::SLOT_USERDATA] = (m_bUserdataChecked != FALSE);

    config.factoryResetTimeSec = m_nFactoryResetTime;
    config.packetSize = m_nPacketSize;
    config.isStartMode = true;
    config.flashLock = (m_bFlashLock != FALSE);

    if (!m_bApChecked && !m_bCpChecked && !m_bCscChecked && !m_bBlChecked &&
        !m_bRePartition && !m_bDeviceInfo && !m_bUserdataChecked && !m_bRtnForSprint) {
        MessageBoxW(L"No binary is selected !", L"Odin Downloader", MB_ICONWARNING);
        return;
    }

    if (!DecompressGzipInputs(config)) {
        return;
    }

    wchar_t pathBuf[MAX_PATH]{};
    auto readSlotPath = [&](int editId) -> std::filesystem::path {
        std::memset(pathBuf, 0, sizeof(pathBuf));
        GetDlgItemTextW(editId, pathBuf, MAX_PATH);
        return (pathBuf[0] != L'\0') ? std::filesystem::path(pathBuf) : std::filesystem::path{};
    };

    config.slotPaths[odin::SLOT_AP] = readSlotPath(IDC_EDIT_AP);
    config.slotPaths[odin::SLOT_CP] = readSlotPath(IDC_EDIT_CP);
    config.slotPaths[odin::SLOT_CSC] = readSlotPath(IDC_EDIT_CSC);
    config.slotPaths[odin::SLOT_BL] = readSlotPath(IDC_EDIT_BL);
    config.slotPaths[odin::SLOT_USERDATA] = readSlotPath(IDC_EDIT_USERDATA);
    config.pitPath = readSlotPath(IDC_EDIT_PIT);

    SetControlsBusy(true);
    ResetPortSlotIndicators();
    m_startTickCount = ::GetTickCount64();

    m_nTotalStartedPorts = CDeviceManager::GetInstance()->StartAllDownloads(config);
    m_nRemainPorts = m_nTotalStartedPorts;
}

void COdin3Dlg::OnBnClickedReset() {
    UpdateData(TRUE);
    m_bUserdataChecked = FALSE;
    m_bBlChecked = FALSE;
    m_bCscChecked = FALSE;
    m_bCpChecked = FALSE;
    m_bApChecked = FALSE;

    m_bRePartition = m_bDefaultRePartition;
    m_bAutoReboot = m_bDefaultAutoReboot;
    m_bFResetTime = m_bDefaultFResetTime;
    m_bFlashLock = m_bDefaultFlashLock;
    m_bNandErase = m_bDefaultNandErase;
    m_bRtnForSprint = FALSE;
    m_bDecompressData = FALSE;
    UpdateData(FALSE);

    SetDlgItemTextW(IDC_EDIT_PIT, L"");
    SetDlgItemTextW(IDC_EDIT_BL, L"");
    SetDlgItemTextW(IDC_EDIT_AP, L"");
    SetDlgItemTextW(IDC_EDIT_CP, L"");
    SetDlgItemTextW(IDC_EDIT_CSC, L"");
    SetDlgItemTextW(IDC_EDIT_USERDATA, L"");
    SetDlgItemTextW(IDC_RICHEDIT_LOG, L"");

    for (int i = 0; i < 80; ++i) {
        if (m_pTimeLabels[i]) {
            m_pTimeLabels[i]->SetWindowTextW(L"");
            m_pTimeLabels[i]->ShowWindow(SW_SHOW);
        }
    }
    ResetPortSlotIndicators();
}

void COdin3Dlg::OnBnClickedPit() {
    CFileDialog dlg(TRUE, nullptr, nullptr, OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT,
                    L"PIT File (*.pit, *.xml)|*.pit;*.xml|");
    if (dlg.DoModal() == IDOK) {
        if (auto* pEdit = reinterpret_cast<CEdit*>(GetDlgItem(IDC_EDIT_PIT))) {
            pEdit->SetSel(0, -1);
            pEdit->ReplaceSel(dlg.GetPathName());
        }
        if (auto* pChk = reinterpret_cast<CButton*>(GetDlgItem(IDC_CHK_RE_PARTITION))) {
            pChk->SetCheck(BST_CHECKED);
        }
    }
}

void COdin3Dlg::HandleFileSlotBrowse(int editId, int checkId, const wchar_t* filter, const wchar_t* /*extHint*/) {
    CFileDialog dlg(TRUE, nullptr, nullptr, OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT, filter);
    if (dlg.DoModal() != IDOK) {
        return;
    }

    CStringW path = dlg.GetPathName();
    CStringW ext = path.Right(3);
    if (ext.CompareNoCase(L"MD5") == 0) {
        SetControlsBusy(true);
        bool valid = ValidateDroppedOrSelectedMd5(path);
        PumpMessagesForMs(1000);
        SetControlsBusy(false);
        CDeviceManager::GetInstance()->ScanRegistryPorts(1);

        if (valid) {
            if (auto* pEdit = reinterpret_cast<CEdit*>(GetDlgItem(editId))) {
                pEdit->SetSel(0, -1);
                pEdit->ReplaceSel(path);
            }
            if (auto* pChk = reinterpret_cast<CButton*>(GetDlgItem(checkId))) {
                pChk->SetCheck(BST_CHECKED);
            }
        } else {
            if (auto* pChk = reinterpret_cast<CButton*>(GetDlgItem(checkId))) {
                pChk->SetCheck(BST_UNCHECKED);
            }
            SetDlgItemTextW(editId, L"");
        }
        UpdateData(TRUE);
    } else {
        if (auto* pEdit = reinterpret_cast<CEdit*>(GetDlgItem(editId))) {
            pEdit->SetSel(0, -1);
            pEdit->ReplaceSel(path);
        }
        if (auto* pChk = reinterpret_cast<CButton*>(GetDlgItem(checkId))) {
            pChk->SetCheck(BST_CHECKED);
        }
        UpdateData(TRUE);
    }
}

void COdin3Dlg::OnBnClickedAp() {
    HandleFileSlotBrowse(IDC_EDIT_AP, IDC_CHK_AP,
                         L"AP File (*.tar, *.md5, *.smd, *.gz, *.tgz)|*.tar;*.md5;*.smd;*.gz;*.tgz|", L"AP");
}

void COdin3Dlg::OnBnClickedCp() {
    HandleFileSlotBrowse(IDC_EDIT_CP, IDC_CHK_CP,
                         L"CP File (*.bin, *.tar, *.md5, *.smd, *.gz, *.tgz)|*.bin;*.tar;*.md5; *.smd;*.gz;*.tgz|", L"CP");
}

void COdin3Dlg::OnBnClickedCsc() {
    HandleFileSlotBrowse(IDC_EDIT_CSC, IDC_CHK_CSC,
                         L"CSC File (*.tar, *.md5, *.gz, *.tgz)|*.tar;*.md5;*.gz;*.tgz|", L"CSC");
}

void COdin3Dlg::OnBnClickedBl() {
    HandleFileSlotBrowse(IDC_EDIT_BL, IDC_CHK_BL,
                         L"BL File (*.tar, *.md5, *.gz, *.tgz)|*.tar;*.md5;*.gz;*.tgz|", L"BL");
}

void COdin3Dlg::OnBnClickedUserdata() {
    HandleFileSlotBrowse(IDC_EDIT_USERDATA, IDC_CHK_USERDATA,
                         L"UMS File (*.tar, *.md5, *.gz, *.tgz)|*.tar;*.md5;*.gz;*.tgz|", L"UMS");
}

void COdin3Dlg::OnBnClickedMassDl() {
    CWnd* pBtn = GetDlgItem(IDC_BTN_MASS_DL);
    CRect rect;
    GetWindowRect(&rect);

    if (m_isMassDlExpanded) {
        if (pBtn) pBtn->SetWindowTextW(L"Mass D/L \x25B6");
        SetWindowPos(nullptr, 0, 0, m_compactWidth, rect.Height(), SWP_NOMOVE | SWP_NOZORDER);
        m_isMassDlExpanded = false;
    } else {
        if (pBtn) pBtn->SetWindowTextW(L"\x25C0");
        SetWindowPos(nullptr, 0, 0, m_expandedWidth, rect.Height(), SWP_NOMOVE | SWP_NOZORDER);
        m_isMassDlExpanded = true;
    }
}

LRESULT COdin3Dlg::OnOdinPortStart(WPARAM wParam, LPARAM lParam) {
    auto* note = reinterpret_cast<OdinUiNotification*>(wParam);
    uint64_t totalBytes = static_cast<uint64_t>(static_cast<uint32_t>(note->param1)) |
                          (static_cast<uint64_t>(static_cast<uint32_t>(note->param2)) << 32);
    int slot = CDeviceManager::GetInstance()->GetSlotForPort(note->comPort);
    CDeviceManager::GetInstance()->GetOrSetSlotTotalBytes(slot, totalBytes);
    return OnOdinLogMessage(wParam, lParam);
}

LRESULT COdin3Dlg::OnOdinPortComplete(WPARAM wParam, LPARAM lParam) {
    auto* note = reinterpret_cast<OdinUiNotification*>(wParam);
    int comPort = note->comPort;

    if (comPort == -1) {
        int results[2]{ 0, 0 };
        CDeviceManager::GetInstance()->CollectThreadResults(results, 2);
        swprintf_s(note->text, 130, L"All threads completed. (succeed %d / failed %d)", results[0], results[1]);
        SetControlsBusy(false);
    } else {
        int slot = CDeviceManager::GetInstance()->GetSlotForPort(comPort);
        if (slot >= 0 && slot < 8 && m_pStatusTexts[slot]) {
            m_pStatusTexts[slot]->SetWindowTextW(L"");
        }
        ::PostMessageW(HWND_BROADCAST, g_wmOdinBroadcast, static_cast<WPARAM>(comPort), 1);

        if (slot >= 0 && slot < 80 && m_pTimeLabels[slot]) {
            ULONGLONG elapsedMs = ::GetTickCount64() - m_startTickCount;
            uint32_t mins = static_cast<uint32_t>(elapsedMs / 1000 / 60);
            uint32_t secs = static_cast<uint32_t>((elapsedMs / 1000) % 60);
            CStringW timeStr;
            timeStr.Format(L" %02u:%02u ", mins, secs);
            if (m_pProgressBars[slot]) {
                m_pProgressBars[slot]->ShowWindow(SW_HIDE);
            }
            m_pTimeLabels[slot]->SetWindowTextW(timeStr);
            m_pTimeLabels[slot]->ShowWindow(SW_SHOW);
            m_pTimeLabels[slot]->Invalidate();
        }

        swprintf_s(note->text, 130, L"Remain Port ....  %d ", --m_nRemainPorts);
        if (slot >= 0 && slot < 8) {
            if (m_pStatusBoxes[slot]) {
                m_pStatusBoxes[slot]->SendMessageW(
                    STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(m_hStatusBitmaps[7]));
                m_pStatusBoxes[slot]->Invalidate();
            }
            if (m_pStatusTexts[slot]) {
                m_pStatusTexts[slot]->SetWindowTextW(L"PASS!");
                m_pStatusTexts[slot]->Invalidate();
            }
        }
    }

    return OnOdinLogMessage(wParam, lParam);
}

void COdin3Dlg::PumpMessagesForMs(DWORD durationMs) {
    ULONGLONG start = ::GetTickCount64();
    MSG msg{};
    while (::GetTickCount64() - start < durationMs) {
        while (::PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            ::TranslateMessage(&msg);
            ::DispatchMessageW(&msg);
        }
        ::Sleep(1);
    }
}

LRESULT COdin3Dlg::OnOdinPortProgress(WPARAM wParam, LPARAM /*lParam*/) {
    auto* note = reinterpret_cast<OdinUiNotification*>(wParam);
    uint64_t sentBytes = static_cast<uint64_t>(static_cast<uint32_t>(note->param1)) |
                         (static_cast<uint64_t>(static_cast<uint32_t>(note->param2)) << 32);

    int slot = CDeviceManager::GetInstance()->GetSlotForPort(note->comPort);
    uint64_t totalBytes = CDeviceManager::GetInstance()->GetOrSetSlotTotalBytes(slot, 0);

    if (slot >= 0 && slot < 8) {
        if (m_pStatusBoxes[slot]) {
            m_pStatusBoxes[slot]->SendMessageW(
                STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(m_hStatusBitmaps[5]));
            m_pStatusBoxes[slot]->Invalidate();
        }
        if (m_pStatusTexts[slot]) {
            m_pStatusTexts[slot]->SetWindowTextW(note->text);
            m_pStatusTexts[slot]->Invalidate();
        }
    }
    if (slot >= 0 && slot < 80 && m_pProgressBars[slot] && totalBytes > 0) {
        int pct = static_cast<int>(static_cast<double>(sentBytes) * 100.0 / static_cast<double>(totalBytes));
        m_pProgressBars[slot]->SendMessageW(PBM_SETPOS, static_cast<WPARAM>(pct), 0);
    }
    return 0;
}

LRESULT COdin3Dlg::OnOdinPortError(WPARAM wParam, LPARAM lParam) {
    auto* note = reinterpret_cast<OdinUiNotification*>(wParam);
    int comPort = note->comPort;
    int slot = CDeviceManager::GetInstance()->GetSlotForPort(comPort);

    if (slot >= 0 && slot < 8) {
        if (m_pStatusBoxes[slot]) {
            m_pStatusBoxes[slot]->SendMessageW(
                STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(m_hStatusBitmaps[6]));
            m_pStatusBoxes[slot]->Invalidate();
        }
        if (m_pStatusTexts[slot]) {
            m_pStatusTexts[slot]->SetWindowTextW(L"FAIL!");
            m_pStatusTexts[slot]->Invalidate();
        }
    }

    for (int i = 0; i < 80; ++i) {
        if (m_pTimeLabels[i]) {
            m_pTimeLabels[i]->SetWindowTextW(L"");
            m_pTimeLabels[i]->ShowWindow(SW_HIDE);
        }
    }

    ::PostMessageW(HWND_BROADCAST, g_wmOdinBroadcast, static_cast<WPARAM>(comPort), static_cast<LPARAM>(-1));
    return OnOdinLogMessage(wParam, lParam);
}

LRESULT COdin3Dlg::OnOdinLogMessage(WPARAM wParam, LPARAM /*lParam*/) {
    static CCriticalSection s_logCs;
    CSingleLock lock(&s_logCs, FALSE);

    auto* note = reinterpret_cast<OdinUiNotification*>(wParam);
    int comPort = note->comPort;
    int slot = (comPort == -1) ? -1 : CDeviceManager::GetInstance()->GetSlotForPort(comPort);

    CStringW line;
    if (comPort == -1) {
        line.Format(L"<OSM> %s\r\n", note->text);
    } else {
        line.Format(L"<ID:%d/%03d> %s\r\n", slot, comPort, note->text);
    }

    auto* pRichEdit = reinterpret_cast<CRichEditCtrl*>(GetDlgItem(IDC_RICHEDIT_LOG));
    if (pRichEdit) {
        lock.Lock();
        CStringW existing;
        pRichEdit->GetWindowTextW(existing);
        existing += line;
        pRichEdit->SetWindowTextW(existing);
        pRichEdit->LineScroll(2);
        lock.Unlock();
    }
    return 0;
}

LRESULT COdin3Dlg::OnOdinPortEvent(WPARAM wParam, LPARAM lParam) {
    auto* note = reinterpret_cast<OdinUiNotification*>(wParam);
    int comPort = note->comPort;
    int evtCode = note->param1;
    int slot = CDeviceManager::GetInstance()->GetSlotForPort(comPort);

    if (evtCode == odin::ODIN_EVT_ADDED) {
        if (slot >= 0 && slot < 80) {
            PostMessageW(WM_ODIN_AUTOSTART, 0, 0);
            wchar_t label[32]{};
            swprintf_s(label, 32, L"%d:[COM%d]", slot, comPort);
            if (m_pPortLabels[slot]) {
                m_pPortLabels[slot]->SendMessageW(
                    STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(m_hStatusBitmaps[1]));
                m_pPortLabels[slot]->Invalidate();
            }
            if (m_pIdLabels[slot]) {
                m_pIdLabels[slot]->SetWindowTextW(label);
                m_pIdLabels[slot]->Invalidate();
            }
        }
        return OnOdinLogMessage(wParam, lParam);
    }

    if (evtCode == odin::ODIN_EVT_REMOVED) {
        if (slot >= 0 && slot < 80) {
            if (m_pPortLabels[slot]) {
                m_pPortLabels[slot]->SendMessageW(
                    STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(m_hStatusBitmaps[3]));
                m_pPortLabels[slot]->Invalidate();
            }
            if (m_pIdLabels[slot]) {
                m_pIdLabels[slot]->SetWindowTextW(L"");
                m_pIdLabels[slot]->Invalidate();
            }
        }
        return OnOdinLogMessage(wParam, lParam);
    }

    if (evtCode == odin::ODIN_EVT_RESET && slot >= 0 && slot < 8) {
        if (m_pStatusBoxes[slot]) {
            m_pStatusBoxes[slot]->SendMessageW(
                STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(m_hStatusBitmaps[8]));
            m_pStatusBoxes[slot]->Invalidate();
        }
        if (m_pStatusTexts[slot]) {
            m_pStatusTexts[slot]->SetWindowTextW(L"RESET!");
            m_pStatusTexts[slot]->Invalidate();
        }
    }
    return 0;
}

void COdin3Dlg::CreateMassDownloadLabels() {
    for (int i = 0; i < 80; ++i) {
        m_ctrlTimeLabels[i].Create(
            L"", WS_CHILD | SS_CENTER | SS_CENTERIMAGE, CRect(0, 0, 0, 0), this, IDC_STATIC_TIME_BASE + i);
        m_ctrlIdLabels[i].Create(
            L"", WS_CHILD | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE, CRect(0, 0, 0, 0), this, IDC_STATIC_ID_BASE + i);
    }

    const int colX[6] = { 585, 659, 733, 807, 880, 954 };
    int idx = 8;
    for (int c = 0; c < 6; ++c) {
        for (int r = 0; r < 12; ++r, ++idx) {
            CRect rcTime(colX[c], 6 + r * 27, colX[c] + 69, 6 + r * 27 + 12);
            CRect rcId(colX[c], 19 + r * 27, colX[c] + 69, 19 + r * 27 + 13);
            MapDialogRect(&rcTime);
            MapDialogRect(&rcId);
            m_ctrlTimeLabels[idx].MoveWindow(&rcTime, TRUE);
            m_ctrlIdLabels[idx].MoveWindow(&rcId, TRUE);
        }
    }
}

void COdin3Dlg::CollectControlPointers() {
    for (int i = 0; i < 8; ++i) {
        m_pStatusBoxes[i] = GetDlgItem(IDC_STATIC_STATUS_BOX_BASE + i);
        m_pStatusTexts[i] = GetDlgItem(IDC_STATIC_STATUS_TEXT_BASE + i);
    }
    for (int j = 0; j < 80; ++j) {
        m_pTimeLabels[j]   = GetDlgItem(IDC_STATIC_TIME_BASE + j);
        m_pProgressBars[j] = GetDlgItem(IDC_PROGRESS_BASE + j);
        m_pPortLabels[j]   = GetDlgItem(IDC_STATIC_PORT_BASE + j);
        m_pIdLabels[j]     = GetDlgItem(IDC_STATIC_ID_BASE + j);
    }
}

void COdin3Dlg::LayoutInitialPortSlots() {
    for (int i = 0; i < 8; ++i) {
        int xDlu = 14 + 70 * i;
        CRect rcBox(xDlu, 16, xDlu + 69, 16 + 40);
        CRect rcProg(xDlu, 59, xDlu + 69, 59 + 14);
        CRect rcPort(xDlu, 87, xDlu + 69, 87 + 14);
        MapDialogRect(&rcBox);
        MapDialogRect(&rcProg);
        MapDialogRect(&rcPort);

        if (m_pStatusBoxes[i])  m_pStatusBoxes[i]->MoveWindow(&rcBox, TRUE);
        if (m_pStatusTexts[i])  m_pStatusTexts[i]->MoveWindow(&rcBox, TRUE);
        if (m_pTimeLabels[i])   m_pTimeLabels[i]->MoveWindow(&rcProg, TRUE);
        if (m_pProgressBars[i]) m_pProgressBars[i]->MoveWindow(&rcProg, TRUE);
        if (m_pPortLabels[i])   m_pPortLabels[i]->MoveWindow(&rcPort, TRUE);
        if (m_pIdLabels[i])     m_pIdLabels[i]->MoveWindow(&rcPort, TRUE);
    }
}

void COdin3Dlg::InitializeControlFonts() {
    LOGFONTW lf{};

    for (int i = 0; i < 8; ++i) {
        std::memset(&lf, 0, sizeof(lf));
        lf.lfHeight = 18;
        lf.lfWeight = FW_BOLD;
        wcscpy_s(lf.lfFaceName, LF_FACESIZE, L"Tahoma");
        auto font = std::make_unique<CFont>();
        if (font->CreateFontIndirectW(&lf)) {
            if (m_pStatusTexts[i]) {
                m_pStatusTexts[i]->SetFont(font.get(), TRUE);
            }
            m_fonts.push_back(std::move(font));
        }
    }

    std::memset(&lf, 0, sizeof(lf));
    lf.lfHeight = 14;
    lf.lfWeight = FW_NORMAL;
    wcscpy_s(lf.lfFaceName, LF_FACESIZE, L"MS Shell Dlg");

    auto smallFont = std::make_unique<CFont>();
    if (smallFont->CreateFontIndirectW(&lf)) {
        for (int j = 0; j < 80; ++j) {
            if (m_pProgressBars[j]) {
                m_pProgressBars[j]->SendMessageW(PBM_SETRANGE, 0, MAKELPARAM(0, 100));
            }
            if (m_pPortLabels[j]) {
                m_pPortLabels[j]->SetFont(smallFont.get(), TRUE);
            }
            if (m_pIdLabels[j]) {
                m_pIdLabels[j]->SetFont(smallFont.get(), TRUE);
            }
            if (m_pTimeLabels[j]) {
                m_pTimeLabels[j]->SetFont(smallFont.get(), TRUE);
            }
        }
        m_fonts.push_back(std::move(smallFont));
    }
}

void COdin3Dlg::LoadIniSettings() {
    const std::filesystem::path iniPath = ResolveIniPath();
    if (::GetFileAttributesW(iniPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        AfxMessageBox(L"Odin3.ini \xD30C\xC77C\xC774 \xC5C6\xC2B5\xB2C8\xB2E4", 0, 0);
        PostMessageW(WM_CLOSE, 0, 0);
        return;
    }

    const wchar_t* iniFile = iniPath.c_str();
    wchar_t buf[260]{};

    auto readInt = [&](const wchar_t* section, const wchar_t* key, const wchar_t* defVal) -> int {
        std::memset(buf, 0, sizeof(buf));
        ::GetPrivateProfileStringW(section, key, defVal, buf, 260, iniFile);
        return ::_wtoi(buf);
    };

    if (readInt(L"Option", L"Warning", L"0") == 1) {
        AfxMessageBox(
            L"Please be sure to delete your Google account(Samsung account) before downloading the binary.\n"
            L"It is not possible to use the device without unlocking.\n"
            L"Changing the partition without unlocking will cause problems.\n\n",
            0, 0);
    }

    m_nFactoryResetTime = readInt(L"Option", L"FactoryResetTime", L"1");
    m_nPacketSize = readInt(L"Option", L"PacketSize", L"1048576");
    m_bStrictVerification = readInt(L"Option", L"StrictVerification", L"0") ? TRUE : FALSE;

    auto loadCheck = [&](const wchar_t* section, const wchar_t* key, const wchar_t* defVal, int ctrlId, BOOL& member) {
        int val = readInt(section, key, defVal);
        if (auto* pChk = reinterpret_cast<CButton*>(GetDlgItem(ctrlId))) {
            pChk->SetCheck(val ? BST_CHECKED : BST_UNCHECKED);
        }
        member = val ? TRUE : FALSE;
    };

    loadCheck(L"APOption", L"RePartition", L"0", IDC_CHK_RE_PARTITION, m_bRePartition);
    loadCheck(L"APOption", L"AutoReboot", L"1", IDC_CHK_AUTO_REBOOT, m_bAutoReboot);
    loadCheck(L"APOption", L"FResetTime", L"1", IDC_CHK_F_RESET_TIME, m_bFResetTime);
    loadCheck(L"APOption", L"FlashLock", L"0", IDC_CHK_FLASH_LOCK, m_bFlashLock);
    loadCheck(L"APOption", L"NandErase", L"0", IDC_CHK_NAND_ERASE, m_bNandErase);

    m_bEnableBl = readInt(L"ButtonOption", L"Bootloader", L"1") ? TRUE : FALSE;
    m_bEnableAp = readInt(L"ButtonOption", L"PDA", L"1") ? TRUE : FALSE;
    m_bEnableCp = readInt(L"ButtonOption", L"Phone", L"1") ? TRUE : FALSE;
    m_bEnableCsc = readInt(L"ButtonOption", L"CSC", L"1") ? TRUE : FALSE;
    m_bEnableUserdata = readInt(L"ButtonOption", L"UMS/PATCH", L"1") ? TRUE : FALSE;

    if (readInt(L"Option", L"OptionEnable", L"1")) {
        m_bOptionEnable = TRUE;
    } else {
        m_bOptionEnable = FALSE;
        const int optIds[5] = {
            IDC_CHK_FLASH_LOCK, IDC_CHK_RE_PARTITION, IDC_CHK_AUTO_REBOOT, IDC_CHK_F_RESET_TIME, IDC_CHK_NAND_ERASE
        };
        for (int id : optIds) {
            if (CWnd* pCtrl = GetDlgItem(id)) {
                pCtrl->EnableWindow(FALSE);
            }
        }
    }

    m_bShowRtnForSprint = readInt(L"Option", L"RtnForSprint", L"0") ? TRUE : FALSE;

    auto loadUiPath = [&](const wchar_t* key, int editId, BOOL& checkFlag) {
        std::memset(buf, 0, sizeof(buf));
        ::GetPrivateProfileStringW(L"UIOption", key, L"", buf, 260, iniFile);
        if (buf[0] != L'\0') {
            if (auto* pEdit = reinterpret_cast<CEdit*>(GetDlgItem(editId))) {
                pEdit->SetSel(0, -1);
                pEdit->ReplaceSel(buf);
            }
            checkFlag = TRUE;
        }
    };

    loadUiPath(L"BL", IDC_EDIT_BL, m_bBlChecked);
    loadUiPath(L"AP", IDC_EDIT_AP, m_bApChecked);
    loadUiPath(L"CP", IDC_EDIT_CP, m_bCpChecked);
    loadUiPath(L"CSC", IDC_EDIT_CSC, m_bCscChecked);
    loadUiPath(L"USERDATA", IDC_EDIT_USERDATA, m_bUserdataChecked);

    ApplySlotButtonPermissions();
    UpdateData(FALSE);

    m_bDefaultAutoReboot = m_bAutoReboot;
    m_bDefaultFResetTime = m_bFResetTime;
    m_bDefaultFlashLock = m_bFlashLock;
    m_bDefaultNandErase = m_bNandErase;
}

void COdin3Dlg::InitializeTabsAndWindowSize() {
    m_tabInfo.InsertItem(0, L"Log");
    m_tabInfo.InsertItem(1, L"Options");
    m_tabInfo.InsertItem(2, L"Pit");
    m_tabInfo.SetCurSel(0);

    if (CWnd* pTips = GetDlgItem(IDC_STATIC_HOME_TIPS)) {
        pTips->SetWindowTextW(
            L"OLD model  : Download one binary    \"(BUILD_VER)_XXX_HOME.tar.md5\"\n"
            L"         ex) G925FXXU3DPA5_G925FOXA3DPA5_G925FXXU3DPA5_HOME.tar.md5\n"
            L"NEW model : Download BL + AP + CP + HOME_CSC");
    }

    CRect winRect;
    CRect clientRect;
    GetWindowRect(&winRect);
    GetClientRect(&clientRect);
    m_expandedWidth = winRect.Width();

    CRect compactDlu(0, 0, 584, 334);
    MapDialogRect(&compactDlu);
    const int nonClientW = winRect.Width() - clientRect.Width();
    m_compactWidth = compactDlu.Width() + nonClientW;
    m_isMassDlExpanded = false;

    SetWindowPos(nullptr, 0, 0, m_compactWidth, winRect.Height(), SWP_NOMOVE | SWP_NOZORDER);

    LoadIniSettings();
    ShowActiveTab(0);
}

void COdin3Dlg::ResetPortSlotIndicators() {
    for (int i = 0; i < 8; ++i) {
        if (m_pStatusTexts[i]) {
            m_pStatusTexts[i]->SetWindowTextW(L"");
        }
        if (m_pStatusBoxes[i]) {
            m_pStatusBoxes[i]->SendMessageW(
                STM_SETIMAGE, IMAGE_BITMAP, reinterpret_cast<LPARAM>(m_hStatusBitmaps[9]));
        }
        if (m_pProgressBars[i]) {
            m_pProgressBars[i]->SendMessageW(PBM_SETPOS, 0, 0);
            m_pProgressBars[i]->ShowWindow(SW_SHOW);
        }
        if (m_pTimeLabels[i]) {
            m_pTimeLabels[i]->SetWindowTextW(L"");
            m_pTimeLabels[i]->ShowWindow(SW_HIDE);
        }
    }
    for (int j = 8; j < 80; ++j) {
        if (m_pProgressBars[j]) {
            m_pProgressBars[j]->SendMessageW(PBM_SETPOS, 0, 0);
            m_pProgressBars[j]->ShowWindow(SW_SHOW);
        }
        if (m_pTimeLabels[j]) {
            m_pTimeLabels[j]->SetWindowTextW(L"");
            m_pTimeLabels[j]->ShowWindow(SW_HIDE);
        }
    }
}

void COdin3Dlg::SetControlsBusy(bool bBusy) {
    const int actionIds[3] = { IDC_BTN_START, IDC_BTN_RESET, IDC_BTN_EXIT };
    const int optionIds[17] = {
        IDC_CHK_FLASH_LOCK, IDC_CHK_RE_PARTITION, IDC_CHK_AUTO_REBOOT, IDC_CHK_F_RESET_TIME, IDC_CHK_NAND_ERASE,
        IDC_CHK_AP, IDC_CHK_CP, IDC_CHK_CSC, IDC_CHK_BL, IDC_CHK_USERDATA,
        IDC_BTN_PIT, IDC_BTN_AP, IDC_BTN_CP, IDC_BTN_CSC, IDC_BTN_BL, IDC_BTN_USERDATA, IDC_BTN_MASS_DL
    };

    BOOL enable = bBusy ? FALSE : TRUE;
    for (int id : actionIds) {
        if (CWnd* p = GetDlgItem(id)) p->EnableWindow(enable);
    }
    for (int id : optionIds) {
        if (CWnd* p = GetDlgItem(id)) p->EnableWindow(enable);
    }

    if (!bBusy) {
        ApplySlotButtonPermissions();
    }
    m_bIsDownloading = bBusy ? TRUE : FALSE;
}

bool COdin3Dlg::VerifyTarMd5File(const std::filesystem::path& filePath) {
    static CCriticalSection s_uiMd5Cs;
    CSingleLock lock(&s_uiMd5Cs, TRUE);

    HWND hMainWnd = AfxGetMainWnd() ? AfxGetMainWnd()->GetSafeHwnd() : nullptr;
    std::string errMsg;
    if (!odin::DownloadEngine::VerifyTarMd5File(filePath, &errMsg)) {
        Win32UiObserver::SendUiNotification(
            hMainWnd, -1, WM_ODIN_LOG_MESSAGE, L"MD5 hash value is invalid", 0, 0);
        return false;
    }
    return true;
}

HBRUSH COdin3Dlg::OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor) {
    HBRUSH hbr = CDialog::OnCtlColor(pDC, pWnd, nCtlColor);
    UINT ctrlId = static_cast<UINT>(pWnd->GetDlgCtrlID());

    if (nCtlColor == CTLCOLOR_STATIC &&
        ((ctrlId >= IDC_STATIC_STATUS_TEXT_BASE && ctrlId < IDC_STATIC_STATUS_TEXT_BASE + 8) ||
         (ctrlId >= IDC_STATIC_TIME_BASE && ctrlId < IDC_STATIC_TIME_BASE + 80) ||
         (ctrlId >= IDC_STATIC_ID_BASE && ctrlId < IDC_STATIC_ID_BASE + 80))) {
        pDC->SetBkMode(TRANSPARENT);
        return reinterpret_cast<HBRUSH>(::GetStockObject(NULL_BRUSH));
    }

    const bool isTabChild =
        ctrlId == IDC_CHK_FLASH_LOCK || ctrlId == IDC_CHK_RE_PARTITION ||
        ctrlId == IDC_CHK_AUTO_REBOOT || ctrlId == IDC_CHK_F_RESET_TIME ||
        ctrlId == IDC_CHK_NAND_ERASE || ctrlId == IDC_CHK_RTN_FOR_SPRINT ||
        ctrlId == IDC_CHK_DEVICE_INFO || ctrlId == IDC_CHK_DECOMPRESS_DATA ||
        ctrlId == IDC_STATIC_AUTO_START;

    if (isTabChild && m_tabBgBrush.GetSafeHandle()) {
        pDC->SetBkMode(OPAQUE);
        pDC->SetBkColor(::GetSysColor(COLOR_WINDOW));
        return static_cast<HBRUSH>(m_tabBgBrush.GetSafeHandle());
    }
    return hbr;
}

void COdin3Dlg::OnBnClickedExit() {
    if (CWnd* pMainWnd = AfxGetMainWnd()) {
        pMainWnd->SendMessageW(WM_CLOSE, 0, 0);
    }
}

void COdin3Dlg::OnSize(UINT nType, int cx, int cy) {
    CDialog::OnSize(nType, cx, cy);
}

bool COdin3Dlg::DecompressGzipInputs(odin::OdinDownloadConfig& config) {
    const int slotEditIds[odin::SLOT_COUNT] = {
        IDC_EDIT_BL, IDC_EDIT_AP, IDC_EDIT_CP, IDC_EDIT_CSC, IDC_EDIT_USERDATA
    };

    for (int i = 0; i < odin::SLOT_COUNT; ++i) {
        if (!config.enableSlot[i]) {
            continue;
        }
        int editId = slotEditIds[i];
        wchar_t pathBuf[MAX_PATH]{};
        GetDlgItemTextW(editId, pathBuf, MAX_PATH);
        std::filesystem::path inPath(pathBuf);
        std::wstring ext = inPath.extension().wstring();
        std::filesystem::path outPath;

        if (::_wcsicmp(ext.c_str(), L".gz") == 0) {
            outPath = inPath;
            outPath.replace_extension();
        } else if (::_wcsicmp(ext.c_str(), L".tgz") == 0) {
            outPath = inPath;
            outPath.replace_extension(L".tar");
        } else {
            continue;
        }

        CGunzipDlg gunzipDlg(this);
        gunzipDlg.SetPaths(inPath, outPath);
        if (gunzipDlg.DoModal() == IDCANCEL) {
            HWND hMainWnd = AfxGetMainWnd() ? AfxGetMainWnd()->GetSafeHwnd() : nullptr;
            Win32UiObserver::SendUiNotification(
                hMainWnd, -1, WM_ODIN_LOG_MESSAGE, L"gunzip canceled ...", 0, 0);
            return false;
        }

        SetDlgItemTextW(editId, outPath.c_str());
    }
    return true;
}

void COdin3Dlg::OnNmCustomDrawProgress2(NMHDR* /*pNMHDR*/, LRESULT* pResult) {
    *pResult = CDRF_DODEFAULT;
}

void COdin3Dlg::ApplySlotButtonPermissions() {
    auto enablePair = [&](int btnId, int chkId, BOOL enabled) {
        if (CWnd* p = GetDlgItem(btnId)) p->EnableWindow(enabled);
        if (CWnd* p = GetDlgItem(chkId)) p->EnableWindow(enabled);
    };
    enablePair(IDC_BTN_BL, IDC_CHK_BL, m_bEnableBl);
    enablePair(IDC_BTN_AP, IDC_CHK_AP, m_bEnableAp);
    enablePair(IDC_BTN_CSC, IDC_CHK_CSC, m_bEnableCsc);
    enablePair(IDC_BTN_CP, IDC_CHK_CP, m_bEnableCp);
    enablePair(IDC_BTN_USERDATA, IDC_CHK_USERDATA, m_bEnableUserdata);
}

bool COdin3Dlg::ValidateDroppedOrSelectedMd5(const wchar_t* filePath) {
    HWND hMainWnd = AfxGetMainWnd() ? AfxGetMainWnd()->GetSafeHwnd() : nullptr;
    Win32UiObserver::SendUiNotification(hMainWnd, -1, WM_ODIN_LOG_MESSAGE, L"Enter CS for MD5..", 0, 0);
    Win32UiObserver::SendUiNotification(hMainWnd, -1, WM_ODIN_LOG_MESSAGE, L"Check MD5.. Do not unplug the cable..", 0, 0);
    Win32UiObserver::SendUiNotification(hMainWnd, -1, WM_ODIN_LOG_MESSAGE, L"Please wait..", 0, 0);
    UpdateWindow();

    if (VerifyTarMd5File(filePath)) {
        Win32UiObserver::SendUiNotification(hMainWnd, -1, WM_ODIN_LOG_MESSAGE, L"Checking MD5 finished Sucessfully..", 0, 0);
        Win32UiObserver::SendUiNotification(hMainWnd, -1, WM_ODIN_LOG_MESSAGE, L"Leave CS..", 0, 0);
        UpdateWindow();
        ::Sleep(1000);
        return true;
    }

    std::filesystem::path p(filePath);
    std::wstring baseName = p.filename().wstring();
    wchar_t errMsg[260]{};
    swprintf_s(errMsg, 260, L"%s is invalid.", baseName.c_str());
    Win32UiObserver::SendUiNotification(hMainWnd, -1, WM_ODIN_LOG_MESSAGE, errMsg, 0, 0);
    Win32UiObserver::SendUiNotification(hMainWnd, -1, WM_ODIN_LOG_MESSAGE, L"End...", 0, 0);
    MessageBoxW(L"md5 error! Binary is invalid", L"Odin Downloader", MB_ICONWARNING);
    UpdateWindow();
    SetControlsBusy(false);
    return false;
}

LRESULT COdin3Dlg::OnOdinAutoStart(WPARAM /*wParam*/, LPARAM /*lParam*/) {
    UpdateData(TRUE);
    int activePorts = CDeviceManager::GetInstance()->GetActivePortCount();
    if (!m_strAutoStartCount.IsEmpty() && activePorts == (m_strAutoStartCount[0] - L'0')) {
        OnBnClickedStart();
    }
    return 0;
}

void COdin3Dlg::OnDropFiles(HDROP hDropInfo) {
    UINT fileCount = ::DragQueryFileW(hDropInfo, 0xFFFFFFFFu, nullptr, 0);
    SetControlsBusy(true);

    for (UINT i = 0; i < fileCount; ++i) {
        UINT len = ::DragQueryFileW(hDropInfo, i, nullptr, 0) + 1;
        std::vector<wchar_t> pathBuf(len, L'\0');
        ::DragQueryFileW(hDropInfo, i, pathBuf.data(), len);

        CStringW fullPath(pathBuf.data());
        CStringW ext = fullPath.Right(3);

        bool md5Valid = (ext.CompareNoCase(L"MD5") == 0) ? ValidateDroppedOrSelectedMd5(fullPath) : true;
        if (md5Valid && (ext.CompareNoCase(L"MD5") == 0 || ext.CompareNoCase(L"TAR") == 0)) {
            int slash = fullPath.ReverseFind(L'\\');
            CStringW fileName = (slash >= 0) ? fullPath.Mid(slash + 1) : fullPath;
            CStringW p3 = fileName.Left(3);
            CStringW p2 = fileName.Left(2);

            auto assignSlot = [&](int editId, int chkId) {
                if (auto* pEdit = reinterpret_cast<CEdit*>(GetDlgItem(editId))) {
                    pEdit->SetSel(0, -1);
                    pEdit->ReplaceSel(pathBuf.data());
                }
                if (auto* pChk = reinterpret_cast<CButton*>(GetDlgItem(chkId))) {
                    pChk->SetCheck(BST_CHECKED);
                }
                UpdateData(TRUE);
            };

            if (p2.CompareNoCase(L"BL") == 0) {
                assignSlot(IDC_EDIT_BL, IDC_CHK_BL);
            } else if (p2.CompareNoCase(L"AP") == 0 ||
                       p3.CompareNoCase(L"ALL") == 0 ||
                       fileName.Left(6).CompareNoCase(L"COMBIN") == 0 ||
                       fileName.Left(6).CompareNoCase(L"KERNEL") == 0) {
                assignSlot(IDC_EDIT_AP, IDC_CHK_AP);
            } else if (p2.CompareNoCase(L"CP") == 0) {
                assignSlot(IDC_EDIT_CP, IDC_CHK_CP);
            } else if (p3.CompareNoCase(L"CSC") == 0 || fileName.Left(8).CompareNoCase(L"HOME_CSC") == 0) {
                assignSlot(IDC_EDIT_CSC, IDC_CHK_CSC);
            } else if (fileName.Left(8).CompareNoCase(L"USERDATA") == 0) {
                assignSlot(IDC_EDIT_USERDATA, IDC_CHK_USERDATA);
            }
        }
    }

    SetControlsBusy(false);
    CDialog::OnDropFiles(hDropInfo);
}

void COdin3Dlg::ShowActiveTab(int sel) {
    auto showGroup = [&](bool logVisible, bool optsVisible, bool pitVisible) {
        int swLog  = logVisible  ? SW_SHOW : SW_HIDE;
        int swOpts = optsVisible ? SW_SHOW : SW_HIDE;
        int swPit  = pitVisible  ? SW_SHOW : SW_HIDE;

        if (CWnd* p = GetDlgItem(IDC_RICHEDIT_LOG))        p->ShowWindow(swLog);
        if (CWnd* p = GetDlgItem(IDC_CHK_FLASH_LOCK))      p->ShowWindow(swOpts);
        if (CWnd* p = GetDlgItem(IDC_CHK_RE_PARTITION))    p->ShowWindow(swOpts);
        if (CWnd* p = GetDlgItem(IDC_CHK_AUTO_REBOOT))     p->ShowWindow(swOpts);
        if (CWnd* p = GetDlgItem(IDC_CHK_F_RESET_TIME))    p->ShowWindow(swOpts);
        if (CWnd* p = GetDlgItem(IDC_CHK_NAND_ERASE))      p->ShowWindow(swOpts);
        if (CWnd* p = GetDlgItem(IDC_CHK_RTN_FOR_SPRINT))  p->ShowWindow((optsVisible && m_bShowRtnForSprint) ? SW_SHOW : SW_HIDE);
        if (CWnd* p = GetDlgItem(IDC_CHK_DEVICE_INFO))     p->ShowWindow(swOpts);
        if (CWnd* p = GetDlgItem(IDC_CHK_DECOMPRESS_DATA)) p->ShowWindow(swOpts);
        if (CWnd* p = GetDlgItem(IDC_STATIC_AUTO_START))   p->ShowWindow(swOpts);
        if (CWnd* p = GetDlgItem(IDC_EDIT_AUTO_START))     p->ShowWindow(swOpts);
        if (CWnd* p = GetDlgItem(IDC_CHK_REBOOT_DOWNLOAD)) p->ShowWindow(swOpts);
        if (CWnd* p = GetDlgItem(IDC_BTN_PIT))             p->ShowWindow(swPit);
        if (CWnd* p = GetDlgItem(IDC_EDIT_PIT))            p->ShowWindow(swPit);
    };

    if (sel == 2) {
        showGroup(false, false, true);
    } else if (sel == 0) {
        showGroup(true, false, false);
    } else {
        showGroup(false, true, false);
    }
    m_tabInfo.SetWindowPos(&CWnd::wndBottom, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void COdin3Dlg::OnTcnSelChangeTabInfo(NMHDR* /*pNMHDR*/, LRESULT* pResult) {
    *pResult = 0;
    int sel = m_tabInfo.GetCurSel();
    if (sel == 2) {
        AfxMessageBox(
            L"Do not use this tab. This tab is for engineers.\n"
            L"Your device will be changed with the pit in CSC file.",
            0, 0);
    }
    ShowActiveTab(sel);
}

void COdin3Dlg::OnBnClickedRebootDownload() {
    CDeviceManager::GetInstance()->RebootAllToOdin();
    UpdateData(TRUE);
}

void COdin3Dlg::OnTimer(UINT_PTR nIDEvent) {
    CDialog::OnTimer(nIDEvent);
}
