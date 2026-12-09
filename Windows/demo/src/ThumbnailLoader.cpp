#include "ThumbnailLoader.h"

#include <algorithm>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>

// gdiplus.h 里用了非限定的 min/max，本项目全局定义了 NOMINMAX，必须先补上。
namespace Gdiplus {
using std::max;
using std::min;
}  // namespace Gdiplus

#include <gdiplus.h>

#include "DemoConfig.h"
#include "HttpJson.h"

namespace {

/** GDI+ 只启动一次，进程退出时交给系统回收（demo 里不值得为它做静态析构顺序的活）。 */
void EnsureGdiplus() {
    static bool started = []() {
        Gdiplus::GdiplusStartupInput input;
        ULONG_PTR token = 0;
        Gdiplus::GdiplusStartup(&token, &input, nullptr);
        return true;
    }();
    (void)started;
}

HBITMAP DecodeToThumbnail(const std::string& bytes, int size) {
    if (bytes.empty() || size <= 0) return nullptr;
    EnsureGdiplus();

    HGLOBAL memory = ::GlobalAlloc(GMEM_MOVEABLE, bytes.size());
    if (memory == nullptr) return nullptr;
    void* destination = ::GlobalLock(memory);
    if (destination == nullptr) {
        ::GlobalFree(memory);
        return nullptr;
    }
    std::memcpy(destination, bytes.data(), bytes.size());
    ::GlobalUnlock(memory);

    IStream* stream = nullptr;
    // 第二个参数 TRUE：流释放时一并释放这块 HGLOBAL。
    if (FAILED(::CreateStreamOnHGlobal(memory, TRUE, &stream)) || stream == nullptr) {
        ::GlobalFree(memory);
        return nullptr;
    }

    HBITMAP result = nullptr;
    {
        Gdiplus::Bitmap source(stream, FALSE);
        if (source.GetLastStatus() == Gdiplus::Ok && source.GetWidth() > 0 &&
            source.GetHeight() > 0) {
            // PixelFormat32bppPARGB 是 gdipluspixelformats.h 里的宏，不能加命名空间前缀。
            Gdiplus::Bitmap canvas(size, size, PixelFormat32bppPARGB);
            Gdiplus::Graphics graphics(&canvas);
            graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            graphics.Clear(Gdiplus::Color(255, 38, 38, 38));

            const double scaleX = static_cast<double>(size) / source.GetWidth();
            const double scaleY = static_cast<double>(size) / source.GetHeight();
            const double scale = scaleX < scaleY ? scaleX : scaleY;
            int width = static_cast<int>(source.GetWidth() * scale);
            int height = static_cast<int>(source.GetHeight() * scale);
            if (width < 1) width = 1;
            if (height < 1) height = 1;
            const int x = (size - width) / 2;
            const int y = (size - height) / 2;
            graphics.DrawImage(&source, x, y, width, height);

            if (canvas.GetHBITMAP(Gdiplus::Color(255, 38, 38, 38), &result) != Gdiplus::Ok) {
                result = nullptr;
            }
        }
    }
    stream->Release();
    return result;
}

}  // namespace

struct ThumbnailLoader::State {
    struct Job {
        unsigned int generation = 0;
        int token = 0;
        std::string url;
    };

    std::mutex mutex;
    std::condition_variable cv;
    std::deque<Job> jobs;
    bool stopping = false;
    unsigned int generation = 0;
    HWND window = nullptr;
    UINT message = 0;
    int iconSize = 88;
};

void ThumbnailLoader::Run(std::shared_ptr<State> state) {
    for (;;) {
        State::Job job;
        {
            std::unique_lock<std::mutex> lock(state->mutex);
            state->cv.wait(lock, [&state]() { return state->stopping || !state->jobs.empty(); });
            if (state->stopping) return;
            job = std::move(state->jobs.front());
            state->jobs.pop_front();
        }
        if (job.generation != state->generation) continue;  // 分类已切换，旧任务不再下载

        std::string bytes;
        std::wstring error;
        if (!httpjson::GetBinary(Utf8ToWide(job.url), &bytes, &error)) continue;

        HBITMAP bitmap = DecodeToThumbnail(bytes, state->iconSize);
        if (bitmap == nullptr) continue;

        Result* result = new Result();
        result->generation = job.generation;
        result->token = job.token;
        result->bitmap = bitmap;
        if (!::PostMessageW(state->window, state->message, 0, reinterpret_cast<LPARAM>(result))) {
            ::DeleteObject(bitmap);
            delete result;
        }
    }
}

ThumbnailLoader::ThumbnailLoader() : state_(std::make_shared<State>()) {
    std::thread([state = state_]() { ThumbnailLoader::Run(state); }).detach();
}

ThumbnailLoader::~ThumbnailLoader() {
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        state_->stopping = true;
        state_->jobs.clear();
    }
    state_->cv.notify_all();
    // 不 join：worker 只持有 State，最多再等一张图超时就会自己退出。
}

void ThumbnailLoader::Start(HWND window, UINT message, int iconSize) {
    std::lock_guard<std::mutex> lock(state_->mutex);
    state_->window = window;
    state_->message = message;
    if (iconSize > 0) state_->iconSize = iconSize;
}

unsigned int ThumbnailLoader::NewGeneration() {
    std::lock_guard<std::mutex> lock(state_->mutex);
    ++state_->generation;
    state_->jobs.clear();
    return state_->generation;
}

void ThumbnailLoader::Request(int token, const std::string& url) {
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        if (state_->stopping || state_->window == nullptr) return;
        State::Job job;
        job.generation = state_->generation;
        job.token = token;
        job.url = url;
        state_->jobs.push_back(std::move(job));
    }
    state_->cv.notify_one();
}

HBITMAP ThumbnailLoader::MakePlaceholder(int size) {
    if (size <= 0) return nullptr;
    BITMAPINFO info;
    std::memset(&info, 0, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = size;
    info.bmiHeader.biHeight = -size;  // top-down
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    void* pixels = nullptr;
    HDC screen = ::GetDC(nullptr);
    HBITMAP bitmap = ::CreateDIBSection(screen, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    ::ReleaseDC(nullptr, screen);
    if (bitmap == nullptr || pixels == nullptr) {
        if (bitmap != nullptr) ::DeleteObject(bitmap);
        return nullptr;
    }
    unsigned int* data = static_cast<unsigned int*>(pixels);
    for (int i = 0; i < size * size; ++i) data[i] = 0xFF303030;  // BGRA：深灰
    return bitmap;
}
