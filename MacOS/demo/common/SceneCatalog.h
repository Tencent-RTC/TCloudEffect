#pragma once

#include <string>
#include <vector>

/**
 * AI 特效场景目录。
 *
 * 分类、名称、图片路径、editingType 与产品图库保持一致；扩展名有 .png/.jpg/.jpeg
 * 混用，不能按 `xxx_imageN.png` 规律硬拼。
 *
 * `giftOnly` 的素材是给观众礼物用的，主播面板不显示（避免误触建流计费），
 * 这里同样过滤掉。
 */
namespace scenes {

struct Item {
    std::wstring name;
    std::string path;      // 相对路径，例如 clothx/clothx_image2.png
    bool giftOnly = false;
};

struct Category {
    std::wstring key;
    std::wstring label;      // tab 文案：换角色 / 换装 / 换风格
    std::wstring title;
    /** 该分类下所有图共用的 editingType（与云特效 SDK 的数值契约一致）。 */
    int editingType = 1;     // 1 style_transfer 2 virtual_tryon 3 subject 4 background
    std::vector<Item> items;
};

/** 场景图片基地址。 */
const char* SceneBase();

/** 三个分类（换角色 / 换装 / 换风格），固定顺序。 */
const std::vector<Category>& Categories();

/** 完整参考图 URL（必须原图，缩略图不能拿去建流）。 */
std::string SceneUrl(const std::string& path);

/**
 * 面板缩略图 URL —— COS 的 imageMogr2 缩放，只把尺寸换成 200×200
 * （不做 webp 转换，GDI+ 直接可解）。
 */
std::string ThumbUrl(const std::string& path);

/** 可见（非 giftOnly）的条目下标；列表控件里显示的就是这一份。 */
std::vector<int> VisibleIndexes(const Category& category);

}  // namespace scenes
