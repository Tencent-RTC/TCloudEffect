// MFC 头必须最先包含（EffectDemoApp.h 会检查 __AFXWIN_H__）。
#include <afxwin.h>
#include <afxole.h>

#include "EffectDemoApp.h"
#include "EffectDemoDlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CEffectDemoApp, CWinApp)
END_MESSAGE_MAP()

CEffectDemoApp::CEffectDemoApp() {}

CEffectDemoApp theApp;

BOOL CEffectDemoApp::InitInstance() {
    CWinApp::InitInstance();

    // TRTC 需要 COM（设备枚举、部分渲染路径），MFC 的 AfxOleInit 顺带把 OLE 起好。
    if (!AfxOleInit()) {
        AfxMessageBox(L"OLE 初始化失败，程序无法启动。");
        return FALSE;
    }

    CEffectDemoDlg dialog;
    m_pMainWnd = &dialog;
    dialog.DoModal();
    m_pMainWnd = nullptr;

    // 模态对话框关闭即退出进程。
    return FALSE;
}
