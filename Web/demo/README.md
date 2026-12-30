# 示例页面

一个**跑通整条链路**的最小页面：进房推流 → 建特效任务 → 订阅合成结果 → 挂断。

> ⚠️ **不要直接双击 `index.html`**。浏览器会拦截 `file://` 下的模块脚本，页面不会工作，
> 也没有任何提示。请先启动下面的静态服务，再用 `http://localhost:...` 打开。

```bash
node serve.mjs          # → http://localhost:5183/demo/index.html
PORT=8080 node serve.mjs   # 换端口
```

页面右上角可以切换中英文（默认跟随浏览器语言；也可以用 `?lang=zh` / `?lang=en` 固定）。

1. 页面上填 **TRTC App ID**、**SecretKey**、以及编辑要求（**提示词**或预设场景）；参考图选填
   （`editing_vu_v2` 下 0~2 张 http(s) URL，旧版与 XX 模型只 1 张）。模型下拉可切
   `editing_vu_v2` / `editing_vu_v1` / `editing_xx_2_2`：XX 模型没有提示词增强，输出分辨率按
   采集方向转成 WxH 像素对。房间号留空会自动生成。
2. 点「创建并连接」
3. 看事件日志；合成结果画面出来后点「挂断」——**挂断才停止计费**

⚠️ 依赖：TRTC SDK 由页面从 CDN 加载（需要外网）、摄像头权限（采集 1280×720）。
SecretKey 只在**浏览器本地**用来签两把 userSig，不会上传到任何服务端。

## 目录

| 文件 | 说明 |
|---|---|
| `index.html` / `styles.css` | 页面 |
| `app.bundle.js` | 打包产物（页面加载的就是它） |
| `trtc-sign.js` | 浏览器本地签 userSig |
| `i18n.js` | 中英文词表与语言切换（中文原文当 key） |
| `config.js` | 本机配置：填好之后页面就是预填状态（**输入框仍可编辑**） |
| `serve.mjs` | 随包附带的极简静态服务 |

只改默认值的话，改 `config.js` 或直接改页面上的输入框即可。
