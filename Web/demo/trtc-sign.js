/**
 * 在浏览器本地签 TRTC 的 userSig。
 *
 * ⚠️ 这一段的意义在于：**SDK SecretKey 一步都不离开这个页面**。
 *    页面上的密码框把它读进来、在这里算出一个有时效的凭证，然后只把**凭证**发出去。
 *    没有任何服务端接口能收到密钥 —— 这正是这个 demo 敢让客户填自己密钥的前提。
 *
 * 算法与 `tls-sig-api-v2` 的 `genUserSig`、以及服务端 SDK 逐字一致：
 *   HMAC-SHA256(secret, "TLS.identifier:<uid>\nTLS.sdkappid:<appid>\nTLS.time:<ts>\nTLS.expire:<ttl>\n")
 *   → 拼成一个 TLS.ver 2.0 的 JSON 文档 → zlib deflate → 腾讯自定义 base64url
 */

const utf8Bytes = (text) => new TextEncoder().encode(text)

function bytesToBase64(bytes) {
  let binary = ''
  // 分块 fromCharCode：大数组一次性 apply 会爆栈
  const chunkSize = 0x8000
  for (let i = 0; i < bytes.length; i += chunkSize) {
    binary += String.fromCharCode.apply(null, bytes.subarray(i, i + chunkSize))
  }
  return btoa(binary)
}

/** 腾讯自定义的 base64url：`+` → `*`，`/` → `-`，`=` → `_`。**不是** RFC4648 那套。 */
const toTencentBase64Url = (bytes) =>
  bytesToBase64(bytes).replace(/\+/g, '*').replace(/\//g, '-').replace(/=/g, '_')

async function hmacSha256(keyBytes, messageBytes) {
  const key = await crypto.subtle.importKey(
    'raw',
    keyBytes,
    { name: 'HMAC', hash: 'SHA-256' },
    false,
    ['sign']
  )
  return new Uint8Array(await crypto.subtle.sign('HMAC', key, messageBytes))
}

/** 原生 deflate 流输出 RFC1950 zlib 格式（带 2 字节头与 adler32），与服务端一致。 */
async function zlibDeflate(bytes) {
  const stream = new Blob([bytes]).stream().pipeThrough(new CompressionStream('deflate'))
  return new Uint8Array(await new Response(stream).arrayBuffer())
}

/**
 * 签一把 TRTC userSig。
 *
 * @param {object} p
 * @param {string|number} p.appId  TRTC SDKAppID
 * @param {string} p.secret        TRTC SDK SecretKey
 * @param {string} p.userId        这个身份要进房的 uid
 * @param {number} [p.ttlSeconds]  有效期，默认 24 小时
 * @returns {Promise<string>} userSig
 */
export async function signTrtcUserSig({ appId, secret, userId, ttlSeconds = 86400 }) {
  if (!crypto?.subtle) {
    throw new Error('当前页面不能做本地签名（需要 WebCrypto）。请用 HTTPS 或 localhost 打开，并换一个较新的浏览器。')
  }
  if (typeof CompressionStream === 'undefined') {
    throw new Error('当前浏览器不支持 CompressionStream，无法在本地签 UserSig。请换 Chrome / Edge / Safari 较新版本。')
  }
  const nowSeconds = Math.floor(Date.now() / 1000)
  const content =
    'TLS.identifier:' + userId + '\n' +
    'TLS.sdkappid:' + Number(appId) + '\n' +
    'TLS.time:' + nowSeconds + '\n' +
    'TLS.expire:' + ttlSeconds + '\n'

  const signature = await hmacSha256(utf8Bytes(secret), utf8Bytes(content))
  const doc =
    `{"TLS.ver":"2.0",` +
    `"TLS.identifier":${JSON.stringify(userId)},` +
    `"TLS.sdkappid":${Number(appId)},` +
    `"TLS.expire":${ttlSeconds},` +
    `"TLS.time":${nowSeconds},` +
    `"TLS.sig":${JSON.stringify(bytesToBase64(signature))}}\n`

  return toTencentBase64Url(await zlibDeflate(utf8Bytes(doc)))
}
