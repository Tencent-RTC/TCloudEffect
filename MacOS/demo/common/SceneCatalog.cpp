#include "SceneCatalog.h"

namespace scenes {
namespace {

const char* const kSceneBase = "https://yunxiao-1309122168.cos.ap-guangzhou.myqcloud.com/ai-demo-res";

Item MakeItem(const wchar_t* name, const char* path, bool giftOnly = false) {
    Item item;
    item.name = name;
    item.path = path;
    item.giftOnly = giftOnly;
    return item;
}

std::vector<Category> BuildCategories() {
    Category avatar;
    avatar.key = L"avatar";
    avatar.label = L"换角色";
    avatar.title = L"主体替换";
    avatar.editingType = 3;  // subject_replacement
    avatar.items = {
        MakeItem(L"古风少女", "charx/charx_image1.jpeg"),
        MakeItem(L"古风少年", "charx/charx_image2.jpeg"),
        MakeItem(L"现代少女", "charx/charx_image3.png"),
        MakeItem(L"现代少年", "charx/charx_image4.png"),
        MakeItem(L"金发少女", "charx/charx_image5.png"),
        MakeItem(L"卷发少年", "charx/charx_image6.png"),
        MakeItem(L"动漫少年", "charx/charx_image7.png"),
        MakeItem(L"动漫少女", "charx/charx_image8.png"),
        MakeItem(L"外星小猫", "charx/charx_image9.jpeg"),
        MakeItem(L"青铜人像", "charx/charx_image10.png"),
        MakeItem(L"3D牛来", "charx/charx_image11.png"),
        MakeItem(L"3D奶蛙", "charx/charx_image12.png", true),
        MakeItem(L"3D袋鼠", "charx/charx_image13.jpg"),
        MakeItem(L"机甲少女", "charx/charx_image14.png", true),
        MakeItem(L"机甲战士", "charx/charx_image15.jpg"),
        MakeItem(L"特战士兵", "charx/charx_image16.jpeg"),
        MakeItem(L"人形机器", "charx/charx_image17.png"),
        MakeItem(L"淡定水豚", "charx/charx_image18.jpeg"),
        MakeItem(L"憨厚熊猫", "charx/charx_image19.png"),
        MakeItem(L"呆萌仓鼠", "charx/charx_image20.png", true),
        MakeItem(L"插画少女", "charx/charx_image21.png"),
        MakeItem(L"卡通少年", "charx/charx_image22.jpeg"),
        MakeItem(L"商务奶蛙", "charx/charx_image23.png"),
        MakeItem(L"天选牛马", "charx/charx_image24.jpeg", true),
    };

    Category tryon;
    tryon.key = L"tryon";
    tryon.label = L"换装";
    tryon.title = L"虚拟试穿";
    tryon.editingType = 2;  // virtual_tryon
    tryon.items = {
        MakeItem(L"黑白先锋装", "clothx/clothx_image2.png"),
        MakeItem(L"银白仙侠袍", "clothx/clothx_image3.png", true),
        MakeItem(L"藏青水手装", "clothx/clothx_image4.png", true),
        MakeItem(L"长风衣套装", "clothx/clothx_image5.png"),
        MakeItem(L"粉色学院装", "clothx/clothx_image6.png"),
        MakeItem(L"古铜战士甲", "clothx/clothx_image7.png"),
        MakeItem(L"棕色文艺装", "clothx/clothx_image8.png"),
        MakeItem(L"黑领学院装", "clothx/clothx_image9.png"),
        MakeItem(L"蓝格学院装", "clothx/clothx_image10.png"),
        MakeItem(L"黑背带裙装", "clothx/clothx_image11.png"),
        MakeItem(L"咖色开衫装", "clothx/clothx_image12.png"),
        MakeItem(L"淡紫吊带装", "clothx/clothx_image13.png"),
        MakeItem(L"玫紫机能装", "clothx/clothx_image14.png"),
        MakeItem(L"高级感西装", "clothx/clothx_image15.png"),
        MakeItem(L"藏蓝通勤装", "clothx/clothx_image16.png"),
        MakeItem(L"酒红条纹装", "clothx/clothx_image17.png"),
        MakeItem(L"浅蓝运动装", "clothx/clothx_image18.png"),
        MakeItem(L"银灰休闲装", "clothx/clothx_image19.png"),
        MakeItem(L"棕格英伦装", "clothx/clothx_image20.png"),
        MakeItem(L"蓝白复古装", "clothx/clothx_image21.png"),
        MakeItem(L"全蓝牛仔装", "clothx/clothx_image22.png"),
        MakeItem(L"灰调晚宴装", "clothx/clothx_image23.png"),
    };

    Category vibe;
    vibe.key = L"vibe";
    vibe.label = L"换风格";
    vibe.title = L"风格迁移";
    vibe.editingType = 1;  // style_transfer
    vibe.items = {
        MakeItem(L"美式卡通", "vibex/vibex_image1.jpg"),
        MakeItem(L"3D卡通", "vibex/vibex_image2.jpg"),
        MakeItem(L"校园动漫", "vibex/vibex_image3.jpg"),
        MakeItem(L"都市动漫", "vibex/vibex_image4.jpg"),
        MakeItem(L"日系动漫", "vibex/vibex_image5.jpg"),
        MakeItem(L"地狱梗图", "vibex/vibex_image6.jpg"),
        MakeItem(L"战队特摄", "vibex/vibex_image7.jpg"),
        MakeItem(L"科幻机甲", "vibex/vibex_image8.jpg"),
        MakeItem(L"潮玩人偶", "vibex/vibex_image10.jpg"),
        MakeItem(L"欧美卡通", "vibex/vibex_image12.jpeg"),
        MakeItem(L"偶像立绘", "vibex/vibex_image13.jpeg"),
        MakeItem(L"影视机甲", "vibex/vibex_image14.png"),
        MakeItem(L"草地小牛", "vibex/vibex_image15.jpeg"),
        MakeItem(L"写实人像", "vibex/vibex_image16.png"),
        MakeItem(L"迪士尼风", "vibex/vibex_image18.png"),
        MakeItem(L"赛璐璐风", "vibex/vibex_image19.png"),
        MakeItem(L"朵拉强森", "vibex/vibex_image20.png"),
        MakeItem(L"日式动漫", "vibex/vibex_image21.png"),
    };

    std::vector<Category> categories;
    categories.push_back(std::move(avatar));
    categories.push_back(std::move(tryon));
    categories.push_back(std::move(vibe));
    return categories;
}

}  // namespace

const char* SceneBase() { return kSceneBase; }

const std::vector<Category>& Categories() {
    static const std::vector<Category> categories = BuildCategories();
    return categories;
}

std::string SceneUrl(const std::string& path) { return std::string(kSceneBase) + "/" + path; }

std::string ThumbUrl(const std::string& path) {
    return SceneUrl(path) + "?imageMogr2/thumbnail/200x200";
}

std::vector<int> VisibleIndexes(const Category& category) {
    std::vector<int> out;
    for (std::size_t i = 0; i < category.items.size(); ++i) {
        if (!category.items[i].giftOnly) out.push_back(static_cast<int>(i));
    }
    return out;
}

}  // namespace scenes
