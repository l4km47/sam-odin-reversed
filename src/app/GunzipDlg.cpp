#include "GunzipDlg.h"
#include "GunzipEngine.h"
#include "Win32Messages.h"

IMPLEMENT_DYNAMIC(CGunzipDlg, CDialog)

BEGIN_MESSAGE_MAP(CGunzipDlg, CDialog)
    ON_MESSAGE(WM_GUNZIP_CONTROL, &CGunzipDlg::OnGunzipControl)
    ON_BN_CLICKED(IDCANCEL, &CGunzipDlg::OnCancel)
    ON_WM_DESTROY()
END_MESSAGE_MAP()

CGunzipDlg::CGunzipDlg(CWnd* pParent)
    : CDialog(CGunzipDlg::IDD, pParent) {
}

CGunzipDlg::~CGunzipDlg() {
    if (m_pWorkerThread) {
        m_cancelFlag.store(true);
        ::WaitForSingleObject(m_pWorkerThread->m_hThread, INFINITE);
        delete m_pWorkerThread;
        m_pWorkerThread = nullptr;
    }
}

void CGunzipDlg::SetPaths(std::filesystem::path inputPath, std::filesystem::path outputPath) {
    m_inputPath = std::move(inputPath);
    m_outputPath = std::move(outputPath);
}

void CGunzipDlg::DoDataExchange(CDataExchange* pDX) {
    CDialog::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_GUNZIP_PROGRESS, m_progressCtrl);
    DDX_Text(pDX, IDC_GUNZIP_STATUS, m_strStatusText);
}

BOOL CGunzipDlg::OnInitDialog() {
    CDialog::OnInitDialog();
    m_progressCtrl.SetRange(0, 100);
    m_strStatusText.Format(L"gunzip %s", m_inputPath.c_str());
    UpdateData(FALSE);

    PostMessageW(WM_GUNZIP_CONTROL, 1, 0);
    return TRUE;
}

UINT __cdecl CGunzipDlg::WorkerThreadProc(LPVOID pParam) {
    auto* dlg = static_cast<CGunzipDlg*>(pParam);
    HWND hWnd = dlg->GetSafeHwnd();

    odin::GunzipJob job;
    bool ok = job.Decompress(
        dlg->m_inputPath,
        dlg->m_outputPath,
        [hWnd](int percent) {
            if (hWnd && ::IsWindow(hWnd)) {
                ::PostMessageW(hWnd, WM_GUNZIP_CONTROL, 2, static_cast<LPARAM>(percent));
            }
        },
        &dlg->m_cancelFlag,
        true);

    if (hWnd && ::IsWindow(hWnd)) {
        ::PostMessageW(hWnd, WM_GUNZIP_CONTROL, 3, ok ? 1 : 0);
    }
    return ok ? 0 : 1;
}

LRESULT CGunzipDlg::OnGunzipControl(WPARAM wParam, LPARAM lParam) {
    switch (wParam) {
        case 1:
            m_cancelFlag.store(false);
            m_pWorkerThread = AfxBeginThread(
                &CGunzipDlg::WorkerThreadProc,
                this,
                THREAD_PRIORITY_NORMAL,
                0,
                CREATE_SUSPENDED);
            if (m_pWorkerThread) {
                m_pWorkerThread->m_bAutoDelete = FALSE;
                m_pWorkerThread->ResumeThread();
            } else {
                EndDialog(IDCANCEL);
            }
            break;
        case 2:
            m_progressCtrl.SetPos(static_cast<int>(lParam));
            break;
        case 3:
            if (m_pWorkerThread) {
                ::WaitForSingleObject(m_pWorkerThread->m_hThread, INFINITE);
                delete m_pWorkerThread;
                m_pWorkerThread = nullptr;
            }
            EndDialog(lParam ? IDOK : IDCANCEL);
            break;
        default:
            break;
    }
    return 0;
}

void CGunzipDlg::OnCancel() {
    m_cancelFlag.store(true);
    if (m_pWorkerThread) {
        ::WaitForSingleObject(m_pWorkerThread->m_hThread, INFINITE);
        delete m_pWorkerThread;
        m_pWorkerThread = nullptr;
    }
    EndDialog(IDCANCEL);
}

void CGunzipDlg::OnDestroy() {
    m_cancelFlag.store(true);
    if (m_pWorkerThread) {
        ::WaitForSingleObject(m_pWorkerThread->m_hThread, INFINITE);
        delete m_pWorkerThread;
        m_pWorkerThread = nullptr;
    }
    CDialog::OnDestroy();
}
