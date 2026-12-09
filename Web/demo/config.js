/**
 * 示例页面的配置 —— 填好之后打开页面就是预填状态。
 *
 * ⚠️ 页面上的输入框**保留可编辑**：临时换 AppID、换参考图时直接在页面上改，不用动这个文件。
 */

export const DEMO_CONFIG = {
  /** 你的 TRTC SDKAppID */
  appId: '',

  /** 你的 TRTC SDK SecretKey —— 只在浏览器本地用来签两把 userSig，不会上传 */
  secret: '',

  /** 公网可取的参考图 URL。⚠️ 不接受本地图片（控制端点的请求体上限是 256 KiB，base64 会撑爆） */
  imageUrl: '',

  /** 房间号。留空则每次自动生成（推荐留空 —— 不同场次用不同房间，避免同名互踢） */
  roomId: '',
}
