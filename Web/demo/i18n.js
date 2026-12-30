/**
 * 验证页的中 / 英双语。
 *
 * 移植自 `demo6-trtc-v2/web/i18n.js`，取舍原样保留：**中文原文当 key**，只养英文表。
 *   - HTML 里写 `data-i18n="开始直播"`，源码本身就是可读的，不用去别处查 key 是什么意思
 *   - 中文态直接返回 key，所以**没有 zh 词表**
 *   - 漏翻的表现是「那个词没变」，不是 undefined，更不是把裸 key 甩到界面上
 *
 * 与 demo6 的差别只有两条：
 *   1. 只支持 zh / en（验证页没有日语需求）；
 *   2. 多了 `data-i18n-key` —— 给**运行时才知道文案**的元素用（状态 pill 之类）。
 *      JS 里 `el.dataset.i18nKey = '特效 idle'`，切语言时 applyI18n() 会重新刷一遍。
 *      只靠 `data-i18n` 的话，这类元素切完语言会停在旧语言上。
 *
 * 日志也参与翻译（和 demo6 不同：那边日志是排查用、故意保持中文；这里的验证页本身
 * 就是交付给客户跑的示例，日志读不懂等于示例不可用）。日志行按原文存起来，切语言时
 * 整段重渲染，不会出现中英混排。
 */

/** 支持的语言。顺序即语言切换器里的顺序 */
export const LANGS = ['zh', 'en']

/** 当前语言的 BCP 47 标签，给 `toLocaleTimeString` 用 */
const LOCALES = { zh: 'zh-CN', en: 'en-US' }

/**
 * 英文词表。**没有 zh 表** —— 中文态由 t() 直接返回 key 本身。
 * key 与 JS / HTML 里的中文原文逐字一致，改中文文案时记得同步改这里
 * （`npm run check:i18n` 会兜底）。
 */
export const EN = {
  // ---------- 页面骨架 ----------
  'TCloudEffect · SDK 验证页': 'TCloudEffect · SDK validation page',
  '界面语言': 'Interface language',
  '不能直接双击打开 index.html': 'Do not open index.html by double-clicking',
  '浏览器会拦截 file:// 下的模块脚本。请用自带的静态服务启动：':
    'Browsers block module scripts on file://. Start the bundled static server instead:',
  '然后访问 http://localhost:5183/demo/index.html。（在 SDK 仓库里则执行 node scripts/serve-demo.mjs。）':
    'Then open http://localhost:5183/demo/index.html. (In the SDK repo, run node scripts/serve-demo.mjs.)',
  '接入流程：填 TRTC 身份 + 参考图并注入 TRTC 模块 → createCameraInput 采集本地 → start() 跑链路 → getResultStream() 输出 AI 结果 → stop() 结束。进房 / 推流 / 建任务 / 订阅全由 TCloudEffectRealtime 内部完成；两把 userSig（主播 / 合成结果）仍由本页在浏览器里本地签出，密钥不离开页面。':
    'Flow: fill in the TRTC identities + image URL and inject the TRTC module → createCameraInput captures locally → start() runs the pipeline → getResultStream() outputs the AI result → stop() ends it. Join / publish / create / subscribe are all handled inside TCloudEffectRealtime; the two userSigs (anchor / composited result) are still signed locally in this page; the secret never leaves the browser.',

  // ---------- 表单 ----------
  'TRTC SDK SecretKey（仅本地验证，禁止用于生产）':
    'TRTC SDK SecretKey (local validation only, never in production)',
  '⚠️ 生产环境必须由业务服务器签发 userSig，禁止把 Secret 放进浏览器。':
    '⚠️ In production your business server must issue userSig; never ship the Secret to the browser.',
  '房间号': 'Room ID',
  '自动生成。数字与字符串是两个不同的房间，这里统一按字符串。':
    'Generated automatically. Numeric and string room IDs are different rooms; this page always uses a string.',
  '编辑方式': 'Editing mode',
  '预设场景': 'Preset scenario',
  '提示词': 'Prompt',
  '非空，不超过 4096 字符。': 'Non-empty, at most 4096 characters.',
  '后端模型': 'Backend model',
  'v1：预设场景 + 1 张参考图；v2：提示词或预设场景 + 最多 2 张参考图，支持提示词增强与输出分辨率。xx22：提示词或预设场景 + 1 张参考图，分辨率按 WxH 下发。':
    'v1: preset scenario + 1 reference image; v2: prompt or preset scenario + up to 2 reference images, with prompt enhancement and output resolution. xx22: prompt or preset scenario + 1 reference image, with WxH output resolution.',
  '启用提示词增强': 'Enable prompt enhancement',
  '参考图 URL（逗号分隔）': 'Image URLs (comma-separated)',
  '选填；公网 http(s)。v1 与 xx22 最多 1 张，v2 最多 2 张；不填表示不使用参考图。':
    'Optional; public http(s). v1 and xx22 allow 1 image, v2 allows up to 2; leave empty to use no reference image.',
  '输出分辨率': 'Output resolution',
  '服务区域': 'Service region',
  '中国大陆（默认）': 'Mainland China (default)',
  '全球（海外）': 'Global (overseas)',
  '海外客户必须显式切换为「全球」；不切换会走中国大陆后端。':
    'Overseas customers must explicitly switch to “Global”; otherwise the mainland China backend is used.',
  '编辑场景': 'Editing type',
  '风格渲染': 'Style rendering',
  '虚拟换衣': 'Virtual outfit change',
  '角色替换': 'Character replacement',
  '背景替换': 'Background replacement',
  '创建并连接': 'Create and connect',
  '修改效果': 'Modify effect',
  '修改方式': 'Modify mode',
  '修改提示词': 'Modify prompt',
  '修改场景': 'Modify scenario',
  '修改参考图 URL（逗号分隔）': 'Modify image URLs (comma-separated)',
  '留空表示本次不使用参考图；v1 旧协议下不会发送图片字段。':
    'Leave empty to use no reference image; on v1 the legacy protocol sends no image field.',
  '应用修改': 'Apply modification',
  '修改结果：{result}': 'Modify result: {result}',
  '挂断': 'Hang up',
  '清空日志': 'Clear log',
  '任务': 'Task',
  '尚未建任务': 'No task yet',
  '任务 ID：{taskId}': 'Task ID: {taskId}',
  '本地预览（编辑输入）': 'Local preview (edit input)',
  '实时合成结果': 'Live composited result',
  '事件日志': 'Event log',

  // ---------- 状态 ----------
  '特效 idle': 'Effect idle',
  '特效 creating': 'Effect creating',
  '特效 active': 'Effect active',
  '特效 failed': 'Effect failed',
  '特效 capturing': 'Effect capturing',
  '特效 connecting': 'Effect connecting',
  '特效 ending': 'Effect ending',

  // ---------- 运行时日志 ----------
  '❌ TRTC App ID 不能为空': '❌ TRTC App ID is required',
  '❌ SecretKey 不能为空': '❌ SecretKey is required',
  '❌ 房间号不能为空': '❌ Room ID is required',
  '❌ 参考图最多 2 张': '❌ At most 2 reference images',
  '❌ v1 最多支持 1 张参考图': '❌ v1 supports at most 1 reference image',
  '❌ 该模型最多支持 1 张参考图': '❌ This model supports at most 1 reference image',
  '❌ 参考图 URL 非法（只接受公网 http(s) URL）':
    '❌ Invalid reference image URL (public http(s) URL only)',
  '❌ 提示词不能为空': '❌ Prompt is required',
  '❌ 提示词不能超过 4096 字符': '❌ The prompt must be at most 4096 characters',
  '❌ 提示词不能使用 editing_vu_v1，请选择 editing_vu_v2':
    '❌ Prompts cannot use editing_vu_v1; choose editing_vu_v2',
  '❌ 编辑场景取值非法': '❌ Invalid editing type',
  '❌ 输出分辨率取值非法': '❌ Invalid output resolution',
  '❌ 后端模型取值非法': '❌ Invalid backend model',
  '❌ 服务区域取值非法': '❌ Invalid service region',
  '服务区域：{region}': 'Service region: {region}',
  '已在本地签出两把 userSig（主播 + 合成结果，密钥未上传）':
    'Signed two userSigs locally (anchor + composited result); the secret never leaves the browser',
  'SDK · {msg}': 'SDK · {msg}',
  '启动失败': 'Startup failed',
  '已挂断（计费停止）': 'Hung up (billing stopped)',
  '挂断出错：{msg}': 'Hangup failed: {msg}',
  '就绪。填好 TRTC App ID / SecretKey 与编辑要求（提示词或预设场景）后点「创建并连接」。':
    'Ready. Fill in the TRTC App ID / SecretKey and an editing requirement (prompt or preset scenario), then click "Create and connect".',
  '⚠️ SDK 内置 TRTC：进房 → 推流 → 建任务 → 订阅 → 输出 AI 结果，全由 TCloudEffectRealtime 完成。':
    '⚠️ The SDK bundles the TRTC flow: join → publish → create → subscribe → output the AI result, all handled by TCloudEffectRealtime.',
  '实时状态 {state}': 'Realtime state {state}',
  '实时错误：{msg}': 'Realtime error: {msg}',
  '实时已开播（AI 结果流订阅中）': 'Realtime is live (subscribing to the AI result stream)',
  '已开始采集并连接…': 'Capturing and connecting…',
  '⚠️ demo/config.js 还没填全 —— 现在是手输模式（SecretKey 也可以填进文件，填好就不用每次手输）':
    '⚠️ demo/config.js is incomplete — manual entry mode (you can also put the SecretKey in the file so you do not retype it)',
}

/** 各语言的词表。zh 故意不在里面 */
const TABLES = { en: EN }

let lang = 'zh'

/** 当前语言 */
export const currentLang = () => lang

/** 当前语言的 BCP 47 标签 */
export const locale = () => LOCALES[lang] || 'zh-CN'

/**
 * 取文案。英文表里找不到就原样返回 key（也就是中文）——
 * 漏翻只表现为一个词没变，不会出现 undefined。
 */
export function t(key) {
  return TABLES[lang]?.[key] ?? key
}

/**
 * 带占位符的取文案：`tf('已进入 RTC 房间 {room}', { room: '123' })`。
 * 先整串查表再替换 `{name}`，语序不同也不会拼错。
 */
export function tf(key, vars) {
  return t(key).replace(/\{(\w+)\}/g, (m, name) => (vars?.[name] ?? m))
}

/** 语言变化时的回调（用于重渲染日志等 JS 生成的文案） */
const listeners = []
export const onLangChange = (fn) => listeners.push(fn)

/** 切语言。同值直接 return（幂等） */
export function setLang(next) {
  if (!LANGS.includes(next) || next === lang) return
  lang = next
  document.documentElement.lang = locale()
  applyI18n()
  listeners.forEach((fn) => {
    try {
      fn(lang)
    } catch (err) {
      // 一个重绘回调炸了不该拖垮其余的
      console.error('[i18n] onLangChange 回调出错：', err)
    }
  })
}

/** 按 `navigator.languages` 猜语言：en 开头 → 英文，其余（含 zh）→ 中文 */
export function sniff() {
  const tags = navigator.languages?.length > 0 ? navigator.languages : [navigator.language || '']
  for (const tag of tags) {
    const s = String(tag).toLowerCase()
    if (s.startsWith('en')) return 'en'
    if (s.startsWith('zh')) return 'zh'
  }
  return 'zh'
}

/**
 * 决定用哪种语言：`?lang=` → 上次的选择（localStorage）→ 浏览器语言 → 中文。
 * URL 参数永远最高优先级，方便现场演示把语言钉死。
 */
export function resolveLang() {
  const own = new URLSearchParams(location.search).get('lang')
  if (LANGS.includes(own)) return own
  try {
    const saved = localStorage.getItem('tcloud-demo-lang')
    if (LANGS.includes(saved)) return saved
  } catch {
    // 隐私模式下 localStorage 可能抛错 —— 当作没存过
  }
  return sniff()
}

/** 启动时定位语言并刷一遍静态文案 */
export function initLang() {
  lang = resolveLang()
  document.documentElement.lang = locale()
  applyI18n()
}

/**
 * 把带 `data-i18n*` 的节点刷成当前语言。
 * 每次**都从属性里的 key 取值**，来回切不会丢原文（不需要备份初始文案）。
 *
 * ⚠️ `data-i18n` 会整块替换 textContent，只能挂在「内容纯是文字」的元素上。
 *    文字与标签混排的（比如一句提示里夹着 <b>），要么先把那段文字单独包一层，
 *    要么在 HTML 里改写成纯文字 —— 不要直接挂在这类元素上。
 */
export function applyI18n(root = document) {
  root.querySelectorAll('[data-i18n]').forEach((el) => {
    el.textContent = t(el.dataset.i18n)
  })
  root.querySelectorAll('[data-i18n-key]').forEach((el) => {
    el.textContent = t(el.dataset.i18nKey)
  })
  root.querySelectorAll('[data-i18n-title]').forEach((el) => {
    el.title = t(el.dataset.i18nTitle)
  })
  root.querySelectorAll('[data-i18n-placeholder]').forEach((el) => {
    el.placeholder = t(el.dataset.i18nPlaceholder)
  })
  root.querySelectorAll('[data-i18n-aria-label]').forEach((el) => {
    el.setAttribute('aria-label', t(el.dataset.i18nAriaLabel))
  })
}

/**
 * 绑定语言切换器（`<select>`）。
 *
 * 选项文案写死在 HTML 里且**不带 data-i18n** —— 「中文 / English」是各种语言的
 * 自称，切到英文时「中文」不该变成 "Chinese"，否则用户就找不到自己那一项了。
 */
export function mountLangSwitch(select) {
  if (!select) return
  select.value = lang
  select.addEventListener('change', () => {
    setLang(select.value)
    if (select.value !== lang) select.value = lang // 传了非法值 → 回弹
    try {
      localStorage.setItem('tcloud-demo-lang', lang)
    } catch {
      // 存不进就算了，下次按浏览器语言猜
    }
  })
}
