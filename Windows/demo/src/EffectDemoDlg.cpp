#include "EffectDemoDlg.h"

#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <memory>
#include <string>

#include "EffectUserId.h"
#include "SceneCatalog.h"
#include "UserSigSource.h"
#include "resource.h"

namespace {

std::wstring StateLabel(TCloudEffectTaskState state) {
    switch (state) {
        case TCloudEffectTaskState::IDLE:
            return L"未开始";
        case TCloudEffectTaskState::CREATING:
            return L"创建任务中";
        case TCloudEffectTaskState::INITIALIZING:
            return L"等待开播（最长 90 秒）";
        case TCloudEffectTaskState::ACTIVE:
            return L"特效已生效（计费中）";
        case TCloudEffectTaskState::ENDING:
            return L"正在停止";
        case TCloudEffectTaskState::ENDED:
            return L"已结束";
        case TCloudEffectTaskState::FAILED:
            return L"失败";
        default:
            return L"未知状态";
    }
}

std::wstring ErrorCodeHint(TCloudEffectErrorCode code) {
    switch (code) {
        case TCloudEffectErrorCode::SERVICE_UNAVAILABLE:
            return L"服务暂不可用（可重试）";
        case TCloudEffectErrorCode::SIGNATURE_INVALID:
            return L"签名无效或已过期，请检查 userSig";
        case TCloudEffectErrorCode::INVALID_REQUEST:
            return L"参数不合法（多为 imageUrl / editingType）";
        case TCloudEffectErrorCode::CONCURRENCY_LIMIT:
            return L"并发超限，请稍后重试";
        case TCloudEffectErrorCode::RESOURCE_UNAVAILABLE:
            return L"服务端资源未就绪（可重试）";
        case TCloudEffectErrorCode::SESSION_NOT_FOUND:
            return L"任务不存在（已回收或已结束）";
        default:
            return L"未知错误码";
    }
}

}  // namespace

struct CEffectDemoDlg::TrtcEvent {
    enum Type { kEnterRoom, kExitRoom, kVideoAvailable, kError, kWarning, kSubEnterRoom, kSubError };

    Type type;
    int code;
    bool available;
    std::string text;

    TrtcEvent() : type(kError), code(0), available(false) {}
};

CEffectDemoDlg::CEffectDemoDlg(CWnd* pParent) : CDialogEx(IDD_EFFECTDEMO_DIALOG, pParent) {}

void CEffectDemoDlg::DoDataExchange(CDataExchange* pDX) {
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_EDIT_LOG, m_editLog);
    DDX_Control(pDX, IDC_TAB_SCENE, m_tabScene);
    DDX_Control(pDX, IDC_LIST_SCENE, m_listScene);
}

BEGIN_MESSAGE_MAP(CEffectDemoDlg, CDialogEx)
    ON_WM_DESTROY()
    ON_WM_TIMER()
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_BN_CLICKED(IDC_BTN_START, &CEffectDemoDlg::OnBnClickedStart)
    ON_BN_CLICKED(IDC_BTN_STOP, &CEffectDemoDlg::OnBnClickedStop)
    ON_BN_CLICKED(IDC_BTN_APPLY_SCENE, &CEffectDemoDlg::OnBnClickedApplyScene)
    ON_BN_CLICKED(IDC_BTN_CLEAR_SCENE, &CEffectDemoDlg::OnBnClickedClearScene)
    ON_NOTIFY(TCN_SELCHANGE, IDC_TAB_SCENE, &CEffectDemoDlg::OnTcnSelchangeTabScene)
    ON_NOTIFY(NM_DBLCLK, IDC_LIST_SCENE, &CEffectDemoDlg::OnNMDblclkListScene)
    ON_MESSAGE(WM_APP_EFFECT_TASK, &CEffectDemoDlg::OnEffectTask)
    ON_MESSAGE(WM_APP_TRTC_EVENT, &CEffectDemoDlg::OnTrtcEvent)
    ON_MESSAGE(WM_APP_THUMB_READY, &CEffectDemoDlg::OnThumbnailReady)
END_MESSAGE_MAP()

/* ================================ 初始化 ================================ */

BOOL CEffectDemoDlg::OnInitDialog() {
    CDialogEx::OnInitDialog();

    // 中文文案在这里设置，.rc 保持 ASCII：rc.exe 不受本机代码页影响。
    SetDlgItemText(IDC_STATIC_LOCAL_LABEL, L"本地预览（anchor 推流）");
    SetDlgItemText(IDC_STATIC_EFFECT_LABEL, L"观众视角（默认流 / AI 流）");
    SetDlgItemText(IDC_BTN_START, L"开始（进房 + 建任务）");
    SetDlgItemText(IDC_BTN_STOP, L"停止并退房");
    SetDlgItemText(IDC_BTN_APPLY_SCENE, L"应用场景");
    SetDlgItemText(IDC_BTN_CLEAR_SCENE, L"清除特效");
    SetStateText(L"未开始");
    SetDlgItemText(IDC_STATIC_INFO, L"taskId=- 剩余=- 秒");

    // 场景面板：换角色 / 换装 / 换风格
    const std::vector<scenes::Category>& categories = scenes::Categories();
    for (std::size_t i = 0; i < categories.size(); ++i) {
        m_tabScene.InsertItem(static_cast<int>(i), categories[i].label.c_str());
    }
    if (!categories.empty()) {
        m_tabScene.SetCurSel(0);
        m_sceneCategory = 0;
    }
    // 缩略图按 DPI 缩放，后台线程下载，加载完成前先用占位图。
    m_iconSize = Scale(88);
    m_thumbs.Start(m_hWnd, WM_APP_THUMB_READY, m_iconSize);
    FillSceneList();

    // 静态链接：接口与实现来自同一份代码，不存在 DLL 与头文件错配。
    AppendLog(L"[SDK] 云特效 SDK version " + Utf8ToWide(TCloudEffect::getVersion()));

    std::wstring error;
    m_config = DemoConfig::Load(ExecutableDirectory() + L"demo.ini", &error);
    if (!m_config.Validate(&error)) {
        AppendLog(L"[配置] " + error);
        SetDlgItemText(IDC_STATIC_INFO, L"请先填写 demo.ini");
    } else {
        // 特效身份留空时先按 demo 规则生成好，界面上能看到最终用的是哪个 id。
        if (m_config.effectUserId.empty()) {
            m_config.effectUserId =
                Utf8ToWide(effectid::MakeEffectUserId(WideToUtf8(m_config.roomId)));
        }
        AppendLog(L"[配置] roomId=" + m_config.roomId + L" anchor=" + m_config.anchorId +
                  L" effect=" + m_config.effectUserId);
        AppendLog(L"[配置] 服务区域=" + std::wstring(m_config.region == 1 ? L"全球" : L"中国大陆"));
        AppendLog(L"[安全] ⚠️ demo 使用本地 SecretKey 签名，仅用于调试；生产环境请由业务服务器签发 userSig");
    }

    m_pTRTCCloud = getTRTCShareInstance();
    if (m_pTRTCCloud == nullptr) {
        AppendLog(L"[TRTC] 获取实例失败");
    } else {
        m_pTRTCCloud->setLogLevel(liteav::TRTCLogLevelInfo);
        m_pTRTCCloud->addCallback(this);
        AppendLog(L"[TRTC] SDK version " + Utf8ToWide(m_pTRTCCloud->getSDKVersion()));
    }

    SetRunningUi(false);
    LayoutControls();
    ClampToWorkArea();
    SetTimer(1, 1000, nullptr);  // 每秒刷新剩余时间
    return TRUE;
}

/* ================================ 布局 ================================ */

int CEffectDemoDlg::Scale(int value) const {
    HDC dc = ::GetDC(m_hWnd);
    const int dpi = (dc != nullptr) ? ::GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc != nullptr) ::ReleaseDC(m_hWnd, dc);
    if (dpi <= 0) return value;
    return ::MulDiv(value, dpi, 96);
}

void CEffectDemoDlg::MoveById(int id, int x, int y, int width, int height) {
    if (CWnd* wnd = GetDlgItem(id)) {
        if (width < 0) width = 0;
        if (height < 0) height = 0;
        wnd->MoveWindow(x, y, width, height);
    }
}

/**
 * 全部按像素手工排布（不做 DDX 位置），因此窗口可以自由缩放。
 * 右侧面板固定宽度，视频区按剩余宽度平分，底部日志固定高度。
 */
void CEffectDemoDlg::LayoutControls() {
    if (!::IsWindow(m_hWnd) || m_editLog.GetSafeHwnd() == nullptr) return;

    CRect client;
    GetClientRect(&client);

    const int margin = Scale(12);
    const int gap = Scale(8);
    const int labelH = Scale(18);
    const int stateH = Scale(18);
    const int buttonH = Scale(30);
    const int panelW = Scale(360);  // 放得下三列缩略图
    const int tabH = Scale(26);

    int panelX = client.Width() - margin - panelW;
    if (panelX < Scale(600)) panelX = Scale(600);
    const int videoAreaW = panelX - margin - gap;
    const int videoW = (videoAreaW - gap) / 2;

    int y = margin;
    MoveById(IDC_STATIC_LOCAL_LABEL, margin, y, videoW, labelH);
    MoveById(IDC_STATIC_EFFECT_LABEL, margin + videoW + gap, y, videoW, labelH);
    y += labelH + Scale(4);

    // 视频区按 16:9 排布（与 1280x720 的采集参数一致）：配合 Fit 渲染，画面完整且几乎没有黑边。
    // 窗口纵向有富余时，余量全部给日志。
    const int minLogH = Scale(110);
    int videoH = videoW * 9 / 16;
    // 状态行 + taskId 行各占一行，两行高度都要预留。
    const int maxVideoH = client.Height() - y - Scale(6) - stateH * 2 - gap - buttonH - gap -
                          minLogH - margin;
    if (maxVideoH > 0 && videoH > maxVideoH) videoH = maxVideoH;
    if (videoH < Scale(120)) videoH = Scale(120);

    MoveById(IDC_STATIC_LOCAL, margin, y, videoW, videoH);
    MoveById(IDC_STATIC_EFFECT, margin + videoW + gap, y, videoW, videoH);

    int stateY = y + videoH + Scale(6);
    MoveById(IDC_STATIC_STATE, margin, stateY, videoW, stateH);
    // taskId 是服务端下发的长串（可能几十个字符），跟状态挤在同一行半幅宽度里会被截断，
    // 所以让它独占一行，宽度用满整个视频区，并且随窗口缩放一起变宽。
    MoveById(IDC_STATIC_INFO, margin, stateY + stateH, videoAreaW, stateH);

    int rowY = stateY + stateH * 2 + gap;
    const int startW = Scale(160);
    const int stopW = Scale(130);
    MoveById(IDC_BTN_START, margin, rowY, startW, buttonH);
    MoveById(IDC_BTN_STOP, margin + startW + gap, rowY, stopW, buttonH);

    rowY += buttonH + gap;
    int logH = client.Height() - rowY - margin;
    if (logH < minLogH) logH = minLogH;
    m_editLog.MoveWindow(margin, rowY, videoAreaW, logH);

    // 右侧：AI 特效面板
    m_tabScene.MoveWindow(panelX, margin, panelW, tabH);
    const int listY = margin + tabH + Scale(4);
    int listH = client.Height() - listY - margin - buttonH - gap;
    if (listH < 0) listH = 0;
    m_listScene.MoveWindow(panelX, listY, panelW, listH);
    const int applyW = (panelW - gap) / 2;
    MoveById(IDC_BTN_APPLY_SCENE, panelX, client.Height() - margin - buttonH, applyW, buttonH);
    MoveById(IDC_BTN_CLEAR_SCENE, panelX + applyW + gap,
             client.Height() - margin - buttonH, panelW - applyW - gap, buttonH);
}

void CEffectDemoDlg::OnSize(UINT nType, int cx, int cy) {
    CDialogEx::OnSize(nType, cx, cy);
    if (nType != SIZE_MINIMIZED) LayoutControls();
}

/** 模板默认 1346x920；在 1366x768 这类屏幕上先缩到工作区 90%，避免一打开就超出屏幕。 */
void CEffectDemoDlg::ClampToWorkArea() {
    CRect window;
    GetWindowRect(&window);
    CRect work;
    if (!::SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0)) return;
    if (work.Width() <= 0 || work.Height() <= 0) return;

    const int maxW = work.Width() - Scale(40);
    const int maxH = work.Height() - Scale(40);
    if (window.Width() <= maxW && window.Height() <= maxH) return;

    const int newW = window.Width() > maxW ? maxW : window.Width();
    const int newH = window.Height() > maxH ? maxH : window.Height();
    const int x = work.left + (work.Width() - newW) / 2;
    const int y = work.top + (work.Height() - newH) / 2;
    SetWindowPos(nullptr, x, y, newW, newH, SWP_NOZORDER);
}

void CEffectDemoDlg::OnGetMinMaxInfo(MINMAXINFO* lpMMI) {
    // 再小就放不下视频区了；1000x700 是能正常操作的底线。
    lpMMI->ptMinTrackSize.x = Scale(1000);
    lpMMI->ptMinTrackSize.y = Scale(700);
    CDialogEx::OnGetMinMaxInfo(lpMMI);
}

/* ================================ 日志/状态 ================================ */

void CEffectDemoDlg::AppendLog(const std::wstring& text) {
    if (m_editLog.GetSafeHwnd() == nullptr) return;
    const CTime now = CTime::GetCurrentTime();
    CString line;
    line.Format(L"[%02d:%02d:%02d] ", now.GetHour(), now.GetMinute(), now.GetSecond());
    line += text.c_str();
    line += L"\r\n";
    const int end = m_editLog.GetWindowTextLength();
    m_editLog.SetSel(end, end);
    m_editLog.ReplaceSel(line);
}

void CEffectDemoDlg::SetStateText(const std::wstring& text) {
    SetDlgItemText(IDC_STATIC_STATE, text.c_str());
}

void CEffectDemoDlg::UpdateInfoText() {
    if (!m_effect.IsValid()) return;
    const std::wstring taskId = Utf8ToWide(m_effect.TaskId());
    CString info;
    info.Format(L"taskId=%s  剩余=%lld 秒", taskId.c_str(), m_effect.RemainingSeconds());
    SetDlgItemText(IDC_STATIC_INFO, info);
}

void CEffectDemoDlg::SetRunningUi(bool running) {
    CWnd* start = GetDlgItem(IDC_BTN_START);
    CWnd* stop = GetDlgItem(IDC_BTN_STOP);
    if (start != nullptr) start->EnableWindow(!running);
    if (stop != nullptr) stop->EnableWindow(running);
    // 「应用场景」「清除特效」始终可用：未进房时只是记录选择。
}

/* ================================ 场景面板 ================================ */

void CEffectDemoDlg::FillSceneList() {
    if (m_listScene.GetSafeHwnd() == nullptr) return;

    m_listScene.DeleteAllItems();
    m_sceneImages.DeleteImageList();
    m_sceneImages.Create(m_iconSize, m_iconSize, ILC_COLOR32, 0, 32);
    m_listScene.SetImageList(&m_sceneImages, LVSIL_NORMAL);
    m_listScene.SetIconSpacing(Scale(108), Scale(128));

    // 占位图：缩略图还没下载完时先撑住格子，避免面板一片空白。
    HBITMAP placeholder = ThumbnailLoader::MakePlaceholder(m_iconSize);
    int placeholderIndex = -1;
    if (placeholder != nullptr) {
        placeholderIndex = ImageList_Add(m_sceneImages.GetSafeHandle(), placeholder, nullptr);
        ::DeleteObject(placeholder);
    }

    // 新代次：之前排队的下载结果会被丢弃，避免串到新分类的格子里。
    m_thumbsGeneration = m_thumbs.NewGeneration();

    const std::vector<scenes::Category>& categories = scenes::Categories();
    if (m_sceneCategory < 0 || m_sceneCategory >= static_cast<int>(categories.size())) return;

    const scenes::Category& category = categories[m_sceneCategory];
    const std::vector<int> visible = scenes::VisibleIndexes(category);
    for (std::size_t i = 0; i < visible.size(); ++i) {
        const scenes::Item& item = category.items[visible[i]];
        m_listScene.InsertItem(static_cast<int>(i), item.name.c_str(), placeholderIndex);
        m_thumbs.Request(static_cast<int>(i), scenes::ThumbUrl(item.path));
    }
    if (m_listScene.GetItemCount() > 0) {
        m_listScene.SetItemState(0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }
}

void CEffectDemoDlg::ClearSceneSelection() {
    if (m_listScene.GetSafeHwnd() == nullptr) return;
    for (int i = 0; i < m_listScene.GetItemCount(); ++i) {
        m_listScene.SetItemState(i, 0, LVIS_SELECTED | LVIS_FOCUSED);
    }
}

int CEffectDemoDlg::SelectedSceneIndex() const {
    if (m_listScene.GetSafeHwnd() == nullptr) return -1;
    POSITION position = m_listScene.GetFirstSelectedItemPosition();
    if (position == nullptr) return -1;
    return m_listScene.GetNextSelectedItem(position);
}

void CEffectDemoDlg::OnTcnSelchangeTabScene(NMHDR* /*pNMHDR*/, LRESULT* pResult) {
    m_sceneCategory = m_tabScene.GetCurSel();
    if (m_sceneCategory < 0) m_sceneCategory = 0;
    FillSceneList();
    *pResult = 0;
}

void CEffectDemoDlg::OnNMDblclkListScene(NMHDR* /*pNMHDR*/, LRESULT* pResult) {
    OnBnClickedApplyScene();
    if (pResult != nullptr) *pResult = 0;
}

/** 后台线程下载完一张缩略图：挂进 ImageList，再给对应格子换图。 */
LRESULT CEffectDemoDlg::OnThumbnailReady(WPARAM /*wParam*/, LPARAM lParam) {
    ThumbnailLoader::Result* result = reinterpret_cast<ThumbnailLoader::Result*>(lParam);
    if (result == nullptr) return 0;

    const bool stale = (result->generation != m_thumbsGeneration);
    if (!stale && result->bitmap != nullptr && m_sceneImages.GetSafeHandle() != nullptr) {
        const int index = ImageList_Add(m_sceneImages.GetSafeHandle(), result->bitmap, nullptr);
        if (index >= 0 && result->token >= 0 && result->token < m_listScene.GetItemCount()) {
            LVITEM item = {};
            item.mask = LVIF_IMAGE;
            item.iItem = result->token;
            item.iImage = index;
            m_listScene.SetItem(&item);
        }
    }
    if (result->bitmap != nullptr) ::DeleteObject(result->bitmap);
    delete result;
    return 0;
}

void CEffectDemoDlg::OnBnClickedApplyScene() {
    const int selection = SelectedSceneIndex();
    if (selection < 0) {
        AppendLog(L"[场景] 先在右侧选一个场景");
        return;
    }
    const std::vector<scenes::Category>& categories = scenes::Categories();
    if (m_sceneCategory < 0 || m_sceneCategory >= static_cast<int>(categories.size())) return;

    const scenes::Category& category = categories[m_sceneCategory];
    const std::vector<int> visible = scenes::VisibleIndexes(category);
    if (selection >= static_cast<int>(visible.size())) return;

    const scenes::Item& item = category.items[visible[selection]];
    AppendLog(L"[场景] " + category.label + L" / " + item.name);
    ApplyScene(scenes::SceneUrl(item.path), category.editingType);
}

void CEffectDemoDlg::OnBnClickedClearScene() {
    if (!m_effect.IsValid()) {
        AppendLog(L"[场景] 当前没有特效任务");
        return;
    }
    StopEffectOnly();
    ClearSceneSelection();
    AppendLog(L"[场景] 已清除特效，重新选场景即可再次生效");
}

/**
 * 选中一个场景/参考图后的统一入口。
 *
 * 未进房：只记下选择，点「开始」时生效；
 * 已进房但没有任务：直接建任务；
 * 任务已终态：销毁旧 client 后重建；
 * 任务在跑：原地换图/换场景（只有 ACTIVE 才会被接受）。
 */
void CEffectDemoDlg::ApplyScene(const std::string& imageUrl, int editingType) {
    if (imageUrl.empty()) {
        AppendLog(L"[场景] 参考图为空");
        return;
    }
    m_config.imageUrl = Utf8ToWide(imageUrl);
    m_config.editingType = editingType;
    AppendLog(L"[场景] 参考图=" + m_config.imageUrl + L" editingType=" +
              std::to_wstring(editingType));

    if (!m_bInRoom) {
        AppendLog(L"[场景] 尚未进房，点「开始」后生效");
        return;
    }
    if (!m_effect.IsValid()) {
        StartEffect();
        return;
    }
    const TCloudEffectTaskState state = m_effect.State();
    if (state == TCloudEffectTaskState::ENDED || state == TCloudEffectTaskState::FAILED) {
        AppendLog(L"[场景] 上一个任务已结束，重新创建");
        m_effect.Destroy();
        StartEffect();
        return;
    }

    const TCloudEffectUpdateResult result = m_effect.Update(imageUrl, editingType);
    switch (result) {
        case TCloudEffectUpdateResult::ACCEPTED:
            // ⚠️ 只代表「信令已下发」，服务端切换失败是异步的（走错误回调）。
            AppendLog(L"[换图] 请求已接受（不代表画面已切换）");
            break;
        case TCloudEffectUpdateResult::NOT_READY:
            AppendLog(L"[换图] 任务还没开播，稍后再试");
            break;
        case TCloudEffectUpdateResult::REJECTED:
            AppendLog(L"[换图] 参考图不合法：需要公网 http(s) 图片，不接受 base64");
            break;
        case TCloudEffectUpdateResult::RELEASED:
            AppendLog(L"[换图] 任务已结束，请重新开始");
            break;
        default:
            AppendLog(L"[换图] 未知返回值");
            break;
    }
}

/* ================================ 启动链路 ================================ */

void CEffectDemoDlg::OnBnClickedStart() {
    if (m_bInRoom || m_effect.IsValid()) {
        AppendLog(L"已经在运行中");
        return;
    }

    std::wstring error;
    if (!m_config.Validate(&error)) {
        MessageBox(error.c_str(), L"配置不完整", MB_ICONWARNING);
        AppendLog(L"[配置] " + error);
        return;
    }
    if (m_pTRTCCloud == nullptr) {
        MessageBox(L"TRTC 实例不可用，请检查 liteav.dll 是否在 exe 同目录。", L"错误", MB_ICONERROR);
        return;
    }

    SetRunningUi(true);
    if (!StartRtc()) {
        SetRunningUi(false);
    }
}

/**
 * 主播和特效两个身份各要一份 userSig（**本地签名，仅 demo**）。
 * 取到后填进 m_sigCache，SDK 的 provider 在 start 之后按 userId 现取（不阻塞）。
 *
 * ⚠️ SecretKey 只用于本地调试；生产环境必须由业务服务器签发短时 userSig。
 */
bool CEffectDemoDlg::ResolveSignatures(std::wstring* error) {
    if (m_config.effectUserId.empty()) {
        const std::string generated = effectid::MakeEffectUserId(WideToUtf8(m_config.roomId));
        m_config.effectUserId = Utf8ToWide(generated);
        AppendLog(L"[特效] 自动生成特效身份 effectUserId=" + m_config.effectUserId);
    }

    const std::string anchorId = WideToUtf8(m_config.anchorId);
    const std::string effectId = WideToUtf8(m_config.effectUserId);

    m_sdkAppIdUtf8 = WideToUtf8(m_config.trtcAppId);
    if (m_sdkAppIdUtf8.empty()) {
        if (error) *error = L"demo.ini 缺少 [trtc] sdkAppId";
        return false;
    }

    AppendLog(L"[签名] 主播身份本地签名…");
    const ussig::Credentials anchor = ussig::Resolve(m_config, anchorId, error);
    if (anchor.userSig.empty()) return false;
    m_anchorSigUtf8 = anchor.userSig;

    AppendLog(L"[签名] 特效身份本地签名…");
    const ussig::Credentials effect = ussig::Resolve(m_config, effectId, error);
    if (effect.userSig.empty()) return false;
    m_effectSigUtf8 = effect.userSig;

    if (m_config.anchorId == m_config.effectUserId) {
        if (error) *error = L"主播身份与特效身份相同，画面永远不会出现";
        return false;
    }

    // provider 的只读快照：两张签名都拿到了才发布，避免 SDK 拿到半套凭证。
    // 发布新快照而不是原地修改：仍在退场的旧 SDK 线程只会读到旧快照。
    {
        std::shared_ptr<const std::map<std::string, std::string>> snapshot =
            std::make_shared<const std::map<std::string, std::string>>(
                std::map<std::string, std::string>{{anchorId, m_anchorSigUtf8},
                                                   {effectId, m_effectSigUtf8}});
        std::lock_guard<std::mutex> lock(m_sigMutex);
        m_sigCache = std::move(snapshot);
    }

    AppendLog(L"[签名] sdkAppId=" + Utf8ToWide(m_sdkAppIdUtf8));
    return true;
}

std::string CEffectDemoDlg::ResolveUserSig(const std::string& userId) {
    std::shared_ptr<const std::map<std::string, std::string>> snapshot;
    {
        std::lock_guard<std::mutex> lock(m_sigMutex);
        snapshot = m_sigCache;
    }
    if (!snapshot) return std::string();
    const std::map<std::string, std::string>::const_iterator it = snapshot->find(userId);
    if (it == snapshot->end()) return std::string();
    // snapshot 是局部 shared_ptr，SDK 在本次调用返回前拷贝完成，引用始终有效。
    return it->second;
}

bool CEffectDemoDlg::StartRtc() {
    std::wstring error;
    if (!ResolveSignatures(&error)) {
        AppendLog(L"[签名] " + error);
        MessageBox(error.c_str(), L"UserSig 获取失败", MB_ICONERROR);
        return false;
    }

    m_anchorIdUtf8 = WideToUtf8(m_config.anchorId);
    m_roomIdUtf8 = WideToUtf8(m_config.roomId);
    m_effectUserIdUtf8 = WideToUtf8(m_config.effectUserId);

    // 编码参数：桌面端建议 720p / 20fps；云特效链路对清晰度更敏感。
    liteav::TRTCVideoEncParam enc;
    enc.videoResolution = liteav::TRTCVideoResolution_1280_720;
    enc.resMode = liteav::TRTCVideoResolutionModeLandscape;
    enc.videoFps = 20;
    enc.videoBitrate = 1500;
    enc.minVideoBitrate = 800;
    m_pTRTCCloud->setVideoEncoderParam(enc);

    // Fit（不是 Fill）：完整展示采集画面，多余区域留黑边，避免边缘被裁掉。
    liteav::TRTCRenderParams render;
    render.rotation = liteav::TRTCVideoRotation0;
    render.fillMode = liteav::TRTCVideoFillMode_Fit;
    render.mirrorType = liteav::TRTCVideoMirrorType_Enable;
    m_pTRTCCloud->setLocalRenderParams(render);

    liteav::TRTCParams params;
    params.sdkAppId = static_cast<uint32_t>(std::strtoul(m_sdkAppIdUtf8.c_str(), nullptr, 10));
    params.userId = m_anchorIdUtf8.c_str();
    params.userSig = m_anchorSigUtf8.c_str();
    params.strRoomId = m_roomIdUtf8.c_str();
    params.role = liteav::TRTCRoleAnchor;

    AppendLog(L"[TRTC] enterRoom room=" + m_config.roomId + L" user=" + m_config.anchorId);
    m_pTRTCCloud->enterRoom(params, liteav::TRTCAppSceneLIVE);

    // 预览与采集与进房解耦：先让用户看到画面，特效任务等进房成功再建。
    m_pTRTCCloud->startLocalPreview(LocalView());
    m_pTRTCCloud->startLocalAudio(liteav::TRTCAudioQualityDefault);
    return true;
}

void CEffectDemoDlg::StartEffect() {
    if (m_effect.IsValid()) return;
    // 没有参考图就不建任务：建任务必然产生特效画面并开始计费，必须有明确的用户选择。
    if (m_config.imageUrl.empty() || m_config.editingType < 1) {
        AppendLog(L"[特效] 还没有选场景，未创建任务");
        return;
    }

    EffectController::Config config;
    config.appId = m_sdkAppIdUtf8;
    config.roomId = WideToUtf8(m_config.roomId);
    config.anchorId = WideToUtf8(m_config.anchorId);
    config.effectUserId = WideToUtf8(m_config.effectUserId);
    config.imageUrl = WideToUtf8(m_config.imageUrl);
    config.editingType = m_config.editingType;
    config.moderation = m_config.moderation;
    config.region = m_config.region;
    // 静态 userSig 已从 SDK 移除：每个控制请求都由这个 provider 现取（查上面的快照）。
    config.userSigProvider = [this](const std::string& userId) {
        return ResolveUserSig(userId);
    };

    if (!m_effect.Create(config, this, m_hWnd, WM_APP_EFFECT_TASK)) {
        AppendLog(L"[特效] 创建失败：参数被 SDK 拒绝（检查 id 规则 / 图片地址 / editingType）");
        MessageBox(L"云特效客户端创建失败，请检查配置与日志。", L"错误", MB_ICONERROR);
        return;
    }

    m_bEffectActive = false;
    m_bEffectVideoAvailable = false;
    AppendLog(L"[特效] 创建任务，参考图=" + m_config.imageUrl);
    m_effect.Start();
}

void CEffectDemoDlg::TryRenderEffect() {
    // ⚠️ 两个条件必须同时满足：任务 ACTIVE 且特效身份的流已可用。
    //    任何一个单独成立都可能是「计费了但没画面」或「有流但任务还没开」。
    if (!m_bEffectActive || !m_bEffectVideoAvailable) return;

    // 有观众实例就用它渲染：同一条实例上切「默认流 ↔ AI 流」才不会闪断/双路并存。
    liteav::ITRTCCloud* cloud = (m_pSubCloud != nullptr) ? m_pSubCloud : m_pTRTCCloud;
    if (cloud == nullptr) return;

    // 右侧同样用 Fit：左右两路要能一一对比，裁切会让对比失真。
    liteav::TRTCRenderParams render;
    render.rotation = liteav::TRTCVideoRotation0;
    render.fillMode = liteav::TRTCVideoFillMode_Fit;
    render.mirrorType = liteav::TRTCVideoMirrorType_Disable;
    cloud->setRemoteRenderParams(m_effectUserIdUtf8.c_str(), liteav::TRTCVideoStreamTypeBig, render);
    // 静音合成结果的音频，避免主播自听回声。
    cloud->muteRemoteAudio(m_effectUserIdUtf8.c_str(), true);
    if (cloud == m_pSubCloud && !m_anchorIdUtf8.empty()) {
        // 切到 AI 流前先停掉默认流，省一路下行带宽。
        cloud->stopRemoteView(m_anchorIdUtf8.c_str(), liteav::TRTCVideoStreamTypeBig);
    }
    cloud->startRemoteView(m_effectUserIdUtf8.c_str(), liteav::TRTCVideoStreamTypeBig,
                           EffectView());
    AppendLog(L"[渲染] 开始渲染特效画面 " + Utf8ToWide(m_effectUserIdUtf8) +
              (cloud == m_pSubCloud ? L"（观众实例）" : L"（主播实例）"));
}

/* ================================ 观众视角（子实例） ================================ */

/**
 * 主播实例拉不到自己的流，所以「默认流」必须由另一个身份的实例去订阅。
 * SDK 为此提供了 createSubCloud()，这里就按它的文档用法：同房间、观众角色、只拉流。
 */
void CEffectDemoDlg::StartSubCloud() {
    if (m_pTRTCCloud == nullptr || m_pSubCloud != nullptr) return;

    const unsigned int seed = ::GetTickCount();
    char buffer[32] = {0};
    std::snprintf(buffer, sizeof(buffer), "sub_%04x%04x", seed & 0xFFFFu,
                  static_cast<unsigned int>(seed >> 8) & 0xFFFFu);
    m_viewerIdUtf8 = buffer;

    std::wstring error;
    const ussig::Credentials viewer = ussig::Resolve(m_config, m_viewerIdUtf8, &error);
    m_viewerSigUtf8 = viewer.userSig;
    if (m_viewerSigUtf8.empty()) {
        AppendLog(L"[观众视角] 子实例签名失败：" + error + L"，右侧只显示 AI 流");
        return;
    }

    m_pSubCloud = m_pTRTCCloud->createSubCloud();
    if (m_pSubCloud == nullptr) {
        AppendLog(L"[观众视角] createSubCloud 失败，右侧只显示 AI 流");
        return;
    }

    m_subCallback.reset(new SubCloudCallback(this));
    m_pSubCloud->setLogLevel(liteav::TRTCLogLevelWarn);
    m_pSubCloud->addCallback(m_subCallback.get());
    // 声音统一由主播实例负责，观众实例只要画面，避免双份音频。
    m_pSubCloud->muteAllRemoteAudio(true);

    liteav::TRTCParams params;
    params.sdkAppId = static_cast<uint32_t>(std::strtoul(m_sdkAppIdUtf8.c_str(), nullptr, 10));
    params.userId = m_viewerIdUtf8.c_str();
    params.userSig = m_viewerSigUtf8.c_str();
    params.strRoomId = m_roomIdUtf8.c_str();
    params.role = liteav::TRTCRoleAudience;

    AppendLog(L"[观众视角] 子实例进房 userId=" + Utf8ToWide(m_viewerIdUtf8));
    m_pSubCloud->enterRoom(params, liteav::TRTCAppSceneLIVE);
}

void CEffectDemoDlg::StopSubCloud() {
    if (m_pSubCloud == nullptr) return;
    AppendLog(L"[观众视角] 释放子实例");
    m_pSubCloud->stopAllRemoteView();
    if (m_subCallback != nullptr) m_pSubCloud->removeCallback(m_subCallback.get());
    m_pSubCloud->exitRoom();
    if (m_pTRTCCloud != nullptr) m_pTRTCCloud->destroySubCloud(m_pSubCloud);
    m_pSubCloud = nullptr;
    m_subCallback.reset();
}

/** 右侧切回默认流（主播原始画面）。 */
void CEffectDemoDlg::ShowDefaultStream() {
    if (m_pSubCloud == nullptr || !m_bInRoom) return;
    if (m_anchorIdUtf8.empty()) return;

    if (!m_effectUserIdUtf8.empty()) {
        m_pSubCloud->stopRemoteView(m_effectUserIdUtf8.c_str(), liteav::TRTCVideoStreamTypeBig);
    }
    m_pSubCloud->startRemoteView(m_anchorIdUtf8.c_str(), liteav::TRTCVideoStreamTypeBig,
                                 EffectView());
    AppendLog(L"[观众视角] 右侧恢复默认流 " + Utf8ToWide(m_anchorIdUtf8));
}

void CEffectDemoDlg::StopEffectOnly() {
    if (m_effect.IsValid()) {
        AppendLog(L"[特效] 停止任务");
        m_effect.Stop();
        // destroy 会确保不再有回调；这也是关闭窗口时唯一安全的顺序。
        m_effect.Destroy();
    }
    m_bEffectActive = false;
    m_bEffectVideoAvailable = false;

    // AI 流可能渲染在观众实例上，也可能在主播实例上，按实际承载的那条停。
    liteav::ITRTCCloud* cloud = (m_pSubCloud != nullptr) ? m_pSubCloud : m_pTRTCCloud;
    if (cloud != nullptr && !m_effectUserIdUtf8.empty()) {
        cloud->muteRemoteAudio(m_effectUserIdUtf8.c_str(), false);
        cloud->stopRemoteView(m_effectUserIdUtf8.c_str(), liteav::TRTCVideoStreamTypeBig);
    }
    // 关键：清除 AI 后右侧不能空着，要回到主播的默认流。
    ShowDefaultStream();

    // 场景预置一并清掉：下次「开始」回到干净状态，想要特效必须重新选场景，
    // 否则「停止后再开始」会复用上次的图，看起来又像自动套特效。
    m_config.imageUrl.clear();
    m_config.editingType = 0;

    SetStateText(L"未开始");
    SetDlgItemText(IDC_STATIC_INFO, L"taskId=- 剩余=- 秒");
}

void CEffectDemoDlg::StopSession() {
    StopSubCloud();
    StopEffectOnly();

    if (m_pTRTCCloud != nullptr) {
        m_pTRTCCloud->stopLocalPreview();
        m_pTRTCCloud->stopLocalAudio();
        if (m_bInRoom) {
            AppendLog(L"[TRTC] exitRoom");
            m_pTRTCCloud->exitRoom();
            m_bInRoom = false;
        }
    }
    SetRunningUi(false);
}

/* ================================ 换图/停止 ================================ */

void CEffectDemoDlg::OnBnClickedStop() { StopSession(); }

/* ================================ 特效回调（UI 线程） ================================ */

void CEffectDemoDlg::OnEffectState(TCloudEffectTaskState state) {
    SetStateText(StateLabel(state));
    AppendLog(L"[特效] 状态 → " + Utf8ToWide(TCloudEffectTaskStateName(state)));
    UpdateInfoText();

    if (state == TCloudEffectTaskState::ACTIVE) {
        m_bEffectActive = true;
        TryRenderEffect();
    } else if (state == TCloudEffectTaskState::ENDED ||
               state == TCloudEffectTaskState::FAILED) {
        m_bEffectActive = false;
        m_bEffectVideoAvailable = false;
        liteav::ITRTCCloud* cloud = (m_pSubCloud != nullptr) ? m_pSubCloud : m_pTRTCCloud;
        if (cloud != nullptr && !m_effectUserIdUtf8.empty()) {
            cloud->muteRemoteAudio(m_effectUserIdUtf8.c_str(), false);
            cloud->stopRemoteView(m_effectUserIdUtf8.c_str(), liteav::TRTCVideoStreamTypeBig);
        }
        // 任务自己结束（超时/被回收）时同样要回到默认流，不能留个黑框。
        ShowDefaultStream();
        AppendLog(L"[特效] 任务已结束，右侧已回到默认流");
    }
}

void CEffectDemoDlg::OnEffectError(TCloudEffectErrorCode code, const std::string& message,
                                   const std::string& detail) {
    AppendLog(L"[特效错误] " + std::to_wstring(static_cast<int>(code)) + L" " +
              ErrorCodeHint(code) + L" | " + Utf8ToWide(message) +
              (detail.empty() ? L"" : L" | " + Utf8ToWide(detail)));
}

void CEffectDemoDlg::OnEffectLog(const std::string& line) {
    AppendLog(L"[特效] " + Utf8ToWide(line));
}

/* ================================ TRTC 回调（TRTC 线程） ================================ */

void CEffectDemoDlg::onError(TXLiteAVError errCode, const char* errMsg, void* /*extraInfo*/) {
    TrtcEvent* event = new TrtcEvent();
    event->type = TrtcEvent::kError;
    event->code = static_cast<int>(errCode);
    event->text = errMsg == nullptr ? std::string() : std::string(errMsg);
    PostTrtcEvent(event);
}

void CEffectDemoDlg::onWarning(TXLiteAVWarning warningCode, const char* warningMsg,
                               void* /*extraInfo*/) {
    TrtcEvent* event = new TrtcEvent();
    event->type = TrtcEvent::kWarning;
    event->code = static_cast<int>(warningCode);
    event->text = warningMsg == nullptr ? std::string() : std::string(warningMsg);
    PostTrtcEvent(event);
}

void CEffectDemoDlg::onEnterRoom(int result) {
    TrtcEvent* event = new TrtcEvent();
    event->type = TrtcEvent::kEnterRoom;
    event->code = result;
    PostTrtcEvent(event);
}

void CEffectDemoDlg::onExitRoom(int reason) {
    TrtcEvent* event = new TrtcEvent();
    event->type = TrtcEvent::kExitRoom;
    event->code = reason;
    PostTrtcEvent(event);
}

void CEffectDemoDlg::onUserVideoAvailable(const char* userId, bool available) {
    TrtcEvent* event = new TrtcEvent();
    event->type = TrtcEvent::kVideoAvailable;
    event->available = available;
    event->text = userId == nullptr ? std::string() : std::string(userId);
    PostTrtcEvent(event);
}

void CEffectDemoDlg::PostTrtcEvent(TrtcEvent* event) {
    if (!::PostMessageW(m_hWnd, WM_APP_TRTC_EVENT, 0, reinterpret_cast<LPARAM>(event))) {
        delete event;  // 窗口已销毁，丢弃即可
    }
}

void CEffectDemoDlg::SubCloudCallback::onError(TXLiteAVError errCode, const char* errMsg,
                                               void* /*extraInfo*/) {
    if (owner_ == nullptr) return;
    TrtcEvent* event = new TrtcEvent();
    event->type = TrtcEvent::kSubError;
    event->code = static_cast<int>(errCode);
    event->text = errMsg == nullptr ? std::string() : std::string(errMsg);
    owner_->PostTrtcEvent(event);
}

void CEffectDemoDlg::SubCloudCallback::onEnterRoom(int result) {
    if (owner_ == nullptr) return;
    TrtcEvent* event = new TrtcEvent();
    event->type = TrtcEvent::kSubEnterRoom;
    event->code = result;
    owner_->PostTrtcEvent(event);
}

/* ================================ 消息处理 ================================ */

LRESULT CEffectDemoDlg::OnEffectTask(WPARAM /*wParam*/, LPARAM lParam) {
    EffectController::RunPendingTask(reinterpret_cast<void*>(lParam));
    return 0;
}

LRESULT CEffectDemoDlg::OnTrtcEvent(WPARAM /*wParam*/, LPARAM lParam) {
    std::unique_ptr<TrtcEvent> event(reinterpret_cast<TrtcEvent*>(lParam));
    if (!event) return 0;

    switch (event->type) {
        case TrtcEvent::kEnterRoom:
            if (event->code > 0) {
                AppendLog(L"[TRTC] 进房成功，耗时 " + std::to_wstring(event->code) + L" ms");
                m_bInRoom = true;
                // 起一个观众身份的子实例，右侧才有「默认流」可拉。
                StartSubCloud();
                // 建任务必须带一张参考图（SDK 的 image_url 是必填），所以不在进房时无条件建：
                // 只有开始前已经挑过场景（demo.ini 预置了 imageUrl）才自动建，
                // 否则等用户主动选——避免「一进房就莫名其妙套上预置特效并开始计费」。
                if (m_config.imageUrl.empty() || m_config.editingType < 1) {
                    SetStateText(L"已进房（未建任务）");
                    AppendLog(L"[特效] 已进房。请在右侧选一个场景，再点「应用场景」开始特效");
                } else {
                    StartEffect();
                }
            } else {
                AppendLog(L"[TRTC] 进房失败，result=" + std::to_wstring(event->code));
                m_bInRoom = false;
                SetRunningUi(false);
            }
            break;
        case TrtcEvent::kExitRoom:
            AppendLog(L"[TRTC] 已退房，reason=" + std::to_wstring(event->code));
            m_bInRoom = false;
            break;
        case TrtcEvent::kVideoAvailable:
            if (event->text == m_effectUserIdUtf8) {
                m_bEffectVideoAvailable = event->available;
                if (event->available) {
                    AppendLog(L"[TRTC] 特效身份的流已可用");
                    TryRenderEffect();
                } else {
                    AppendLog(L"[TRTC] 特效身份的流已断开");
                    if (m_pTRTCCloud != nullptr) {
                        m_pTRTCCloud->stopRemoteView(m_effectUserIdUtf8.c_str(),
                                                    liteav::TRTCVideoStreamTypeBig);
                    }
                }
            } else {
                AppendLog(L"[TRTC] 远端用户 " + Utf8ToWide(event->text) + L" 视频 " +
                          (event->available ? L"可用" : L"不可用"));
            }
            break;
        case TrtcEvent::kError:
            AppendLog(L"[TRTC 错误] " + std::to_wstring(event->code) + L" " +
                      Utf8ToWide(event->text));
            break;
        case TrtcEvent::kWarning:
            AppendLog(L"[TRTC 警告] " + std::to_wstring(event->code) + L" " +
                      Utf8ToWide(event->text));
            break;
        case TrtcEvent::kSubEnterRoom:
            if (event->code > 0) {
                AppendLog(L"[观众视角] 子实例进房成功，右侧开始拉默认流");
                if (m_bEffectActive) {
                    // AI 流已经在主播实例上渲染了，把它挪到观众实例，保证右侧只有一个画面源。
                    if (m_pTRTCCloud != nullptr && !m_effectUserIdUtf8.empty()) {
                        m_pTRTCCloud->stopRemoteView(m_effectUserIdUtf8.c_str(),
                                                     liteav::TRTCVideoStreamTypeBig);
                    }
                    TryRenderEffect();
                } else {
                    ShowDefaultStream();
                }
            } else {
                AppendLog(L"[观众视角] 子实例进房失败 result=" +
                          std::to_wstring(event->code) + L"，右侧只能显示 AI 流");
            }
            break;
        case TrtcEvent::kSubError:
            AppendLog(L"[观众视角] 子实例错误 " + std::to_wstring(event->code) + L" " +
                      Utf8ToWide(event->text));
            break;
    }
    return 0;
}

void CEffectDemoDlg::OnTimer(UINT_PTR nIDEvent) {
    if (nIDEvent == 1) UpdateInfoText();
    CDialogEx::OnTimer(nIDEvent);
}

/* ================================ 收尾 ================================ */

void CEffectDemoDlg::OnDestroy() {
    KillTimer(1);

    // 顺序是硬约束：先停特效任务（否则服务端会继续计费到心跳超时），再退房。
    StopSession();

    if (m_pTRTCCloud != nullptr) {
        m_pTRTCCloud->removeCallback(this);
        m_pTRTCCloud = nullptr;
    }

    DrainPendingMessages();
    CDialogEx::OnDestroy();
}

void CEffectDemoDlg::DrainPendingMessages() {
    MSG message;
    // SDK 已 destroy，残留的回调体必须执行一次才能释放内部资源（体内部是失效检查）。
    while (::PeekMessageW(&message, m_hWnd, WM_APP_EFFECT_TASK, WM_APP_EFFECT_TASK, PM_REMOVE)) {
        EffectController::RunPendingTask(reinterpret_cast<void*>(message.lParam));
    }
    while (::PeekMessageW(&message, m_hWnd, WM_APP_TRTC_EVENT, WM_APP_TRTC_EVENT, PM_REMOVE)) {
        delete reinterpret_cast<TrtcEvent*>(message.lParam);
    }
    while (::PeekMessageW(&message, m_hWnd, WM_APP_THUMB_READY, WM_APP_THUMB_READY, PM_REMOVE)) {
        ThumbnailLoader::Result* result =
            reinterpret_cast<ThumbnailLoader::Result*>(message.lParam);
        if (result != nullptr) {
            if (result->bitmap != nullptr) ::DeleteObject(result->bitmap);
            delete result;
        }
    }
}

HWND CEffectDemoDlg::LocalView() const { return ::GetDlgItem(m_hWnd, IDC_STATIC_LOCAL); }

HWND CEffectDemoDlg::EffectView() const { return ::GetDlgItem(m_hWnd, IDC_STATIC_EFFECT); }
