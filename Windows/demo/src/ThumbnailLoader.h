#pragma once

#include <windows.h>

#include <memory>
#include <string>

/**
 * 场景缩略图加载器：后台线程下载 + GDI+ 解码缩放，完成后 PostMessage 回 UI 线程。
 *
 * 为什么异步：面板一次要 20 张图，同步下载会把窗口卡住十几秒。
 * 为什么用共享 State：关闭窗口时不能等下载结束（单张超时 8 秒），线程只持有 State，
 * 对话框销毁后它自己跑完退出，消息投不出去就丢弃。
 *
 * 缩略图使用 COS 的 imageMogr2 缩放接口（200×200）。
 */
class ThumbnailLoader {
public:
    struct Result {
        unsigned int generation;  // 分类切换后旧结果要丢弃
        int token;                // 列表项下标
        HBITMAP bitmap;           // 调用方负责 DeleteObject
    };

    ThumbnailLoader();
    ~ThumbnailLoader();

    ThumbnailLoader(const ThumbnailLoader&) = delete;
    ThumbnailLoader& operator=(const ThumbnailLoader&) = delete;

    void Start(HWND window, UINT message, int iconSize);

    /** 切换分类时调用，旧代次的返回结果会被忽略。 */
    unsigned int NewGeneration();

    void Request(int token, const std::string& url);

    /** 纯色占位图（32bpp），加载完成前先占住位置。 */
    static HBITMAP MakePlaceholder(int size);

private:
    struct State;
    static void Run(std::shared_ptr<State> state);

    std::shared_ptr<State> state_;
};
