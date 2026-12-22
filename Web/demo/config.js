/**
 * 示例页面的配置 —— 填好之后打开页面就是预填状态。
 *
 * ⚠️ 页面上的输入框**保留可编辑**：临时换 AppID、换提示词或参考图时直接在页面上改，不用动这个文件。
 */

export const DEMO_CONFIG = {
  /** 你的 TRTC SDKAppID */
  appId: '',

  /** 你的 TRTC SDK SecretKey —— 只在浏览器本地用来签两把 userSig，不会上传 */
  secret: '',

  /** 编辑方式：`prompt`（推荐）或 `editingType` */
  editMode: 'prompt',

  /** 提示词（v2 且 editMode = prompt 时使用），非空、不超过 1000 字 */
  prompt: '将画面背景变为雪山，保留人物动作',

  /** 后端模型：2 = editing_vu_v2（支持提示词与预设场景），1 = editing_vu_v1（仅预设场景） */
  model: 2,

  /** 是否启用提示词增强（仅 prompt 路径生效） */
  enhancePrompt: true,

  /** 参考图：公网 http(s) URL；v1 最多 1 张（用 imageUrl），v2 最多 2 张；留空表示不使用参考图 */
  imageUrls: [],

  /** 输出分辨率（仅 v2）：1 = 720p（默认），2 = 1080p */
  resolution: 1,

  /** editMode = editingType 时使用：1 风格渲染 / 2 虚拟换衣 / 3 角色替换 / 4 背景替换 */
  editingType: 3,

  /** 旧版单张参考图（仍兼容；与 imageUrls 二选一） */
  imageUrl: '',

  /** 房间号。留空则每次自动生成（推荐留空 —— 不同场次用不同房间，避免同名互踢） */
  roomId: '',
}
