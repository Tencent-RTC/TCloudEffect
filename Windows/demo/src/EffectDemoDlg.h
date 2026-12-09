#pragma once

#include "afxdialogex.h"

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

#include "DemoConfig.h"
#include "EffectController.h"
#include "ITRTCCloud.h"
#include "ThumbnailLoader.h"
#include "resource.h"

#define WM_APP_EFFECT_TASK (WM_APP + 1)
#define WM_APP_TRTC_EVENT (WM_APP + 2)
#define WM_APP_THUMB_READY (WM_APP + 3)

/**
 * 主对话框。
 *
 * 左：本地预览；中：特效画面；右：AI 特效面板（换角色 / 换装 / 换风格）；
 * 下：参考图与日志。
 *
 * 同时扮演两个角色：
 *   - TRTC 的事件回调（`liteav::ITRTCCloudCallback`）—— 在 **TRTC 线程**上被调用；
 *   - 云特效 SDK 的 Listener —— EffectController 已把回调整体投递到窗口线程。
 * 以此保证：只有 UI 线程碰控件和渲染 API。
 */
class CEffectDemoDlg : public CDialogEx,
                       public liteav::ITRTCCloudCallback,
                       public EffectController::Listener {
public:
    explicit CEffectDemoDlg(CWnd* pParent = nullptr);

    enum { IDD = IDD_EFFECTDEMO_DIALOG };

protected:
    void DoDataExchange(CDataExchange* pDX) override;
    BOOL OnInitDialog() override;

    afx_msg void OnDestroy();
    afx_msg void OnTimer(UINT_PTR nIDEvent);
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* lpMMI);
    afx_msg void OnBnClickedStart();
    afx_msg void OnBnClickedStop();
    afx_msg void OnBnClickedApplyScene();
    afx_msg void OnBnClickedClearScene();
    afx_msg void OnTcnSelchangeTabScene(NMHDR* pNMHDR, LRESULT* pResult);
    afx_msg void OnNMDblclkListScene(NMHDR* pNMHDR, LRESULT* pResult);
    afx_msg LRESULT OnEffectTask(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnTrtcEvent(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnThumbnailReady(WPARAM wParam, LPARAM lParam);

    DECLARE_MESSAGE_MAP()

    /* ---- EffectController::Listener（UI 线程）---- */
    void OnEffectState(TCloudEffectTaskState state) override;
    void OnEffectError(TCloudEffectErrorCode code, const std::string& message,
                       const std::string& detail) override;
    void OnEffectLog(const std::string& line) override;

    /* ---- liteav::ITRTCCloudCallback（TRTC 线程，只能 PostMessage）---- */
    void onError(TXLiteAVError errCode, const char* errMsg, void* extraInfo) override;
    void onWarning(TXLiteAVWarning warningCode, const char* warningMsg, void* extraInfo) override;
    void onEnterRoom(int result) override;
    void onExitRoom(int reason) override;
    void onUserVideoAvailable(const char* userId, bool available) override;

private:
    struct TrtcEvent;

    /**
     * 子实例（观众身份）的回调。
     *
     * 主播实例拉不到自己的流，所以右侧要显示「默认流」就必须有一个独立身份的实例在
     * 同一个房间里订阅主播。
     */
    class SubCloudCallback : public liteav::ITRTCCloudCallback {
    public:
        explicit SubCloudCallback(CEffectDemoDlg* owner) : owner_(owner) {}

        void onError(TXLiteAVError errCode, const char* errMsg, void* extraInfo) override;
        void onWarning(TXLiteAVWarning warningCode, const char* warningMsg,
                       void* extraInfo) override {}
        void onEnterRoom(int result) override;
        void onExitRoom(int reason) override {}

    private:
        CEffectDemoDlg* owner_;
    };


    int Scale(int value) const;
    void MoveById(int id, int x, int y, int width, int height);
    void LayoutControls();
    void ClampToWorkArea();

    void AppendLog(const std::wstring& text);
    void SetStateText(const std::wstring& text);
    void UpdateInfoText();
    void PostTrtcEvent(TrtcEvent* event);
    void DrainPendingMessages();

    void FillSceneList();
    void ClearSceneSelection();
    int SelectedSceneIndex() const;
    /** 选中一个场景/参考图：未进房只记录，已进房则建任务或原地换图。 */
    void ApplyScene(const std::string& imageUrl, int editingType);

    bool ResolveSignatures(std::wstring* error);
    /**
     * SDK 的 userSig 现取来源。SDK 每 10 秒保活一次，必须**查缓存、不阻塞**；
     * 缓存由 ResolveSignatures 在 start 之前填好（只读快照）。
     */
    std::string ResolveUserSig(const std::string& userId);
    bool StartRtc();
    void StartEffect();
    void TryRenderEffect();

    /* ---- 观众视角（子实例）---- */
    void StartSubCloud();
    void StopSubCloud();
    void ShowDefaultStream();
    /** 只停特效任务，留在房间里（面板「清除」用）。 */
    void StopEffectOnly();
    void StopSession();
    void SetRunningUi(bool running);

    HWND LocalView() const;
    HWND EffectView() const;

    CEdit m_editLog;
    CTabCtrl m_tabScene;
    CListCtrl m_listScene;
    CImageList m_sceneImages;
    ThumbnailLoader m_thumbs;
    unsigned int m_thumbsGeneration = 0;
    int m_iconSize = 88;
    int m_sceneCategory = 0;

    DemoConfig m_config;
    liteav::ITRTCCloud* m_pTRTCCloud = nullptr;   // 主播实例（推流）
    liteav::ITRTCCloud* m_pSubCloud = nullptr;   // 观众实例（只拉流）
    std::unique_ptr<SubCloudCallback> m_subCallback;

    EffectController m_effect;

    bool m_bInRoom = false;
    bool m_bEffectActive = false;
    bool m_bEffectVideoAvailable = false;

    // UTF-8 副本：TRTC 的 const char* 参数必须在调用期间保持有效。
    std::string m_anchorIdUtf8;
    /** demo.ini 的 [trtc] sdkAppId，本地签名与 TRTC 进房共用。 */
    std::string m_sdkAppIdUtf8;
    std::string m_anchorSigUtf8;
    std::string m_effectSigUtf8;
    std::string m_roomIdUtf8;
    std::string m_effectUserIdUtf8;
    std::string m_viewerIdUtf8;
    std::string m_viewerSigUtf8;

    /**
     * userId → userSig，供 SDK 的 provider 现取。每次会话发布一份**不可变快照**：
     * 旧的 SDK 线程即使还没退干净，也只会读到旧快照，不会踩到被释放的字符串。
     */
    std::shared_ptr<const std::map<std::string, std::string>> m_sigCache;
    std::mutex m_sigMutex;
};
