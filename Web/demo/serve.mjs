#!/usr/bin/env node
/**
 * 起一个极简静态服务，只用来跑验证页。
 *
 * ⚠️ 故意不用 express：这一期只有一个验证页，不需要那套中间件能力，多一个依赖就多一处要维护。
 */

import { createServer } from 'node:http'
import { readFile } from 'node:fs/promises'
import { existsSync } from 'node:fs'
import { fileURLToPath } from 'node:url'
import { dirname, join, resolve, extname, normalize } from 'node:path'

const here = dirname(fileURLToPath(import.meta.url))
const root = resolve(here, '..')
const PORT = Number(process.env.PORT || 5183)

const MIME = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.mjs': 'text/javascript; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.map': 'application/json; charset=utf-8',
}

/**
 * 不往外吐的东西：`config.js` 里放着 SecretKey（虽然是本机服务，没必要多一个口子）。
 */
const DENY = new Set(['/demo/config.js', '/demo/config.example.js', '/demo/entry.js'])

/**
 * 同源代理 —— **排障用**，默认不走它。
 *
 * 控制端点 2026-10-19 起已回 `Access-Control-Allow-Headers: content-type`
 * （它强制 `Content-Type: application/json`，必然触发预检；之前就是缺这个头，
 *  浏览器直连一定被拦）。所以验证页默认**直连**。
 * 端点不对外暴露；要用代理时通过构建期注入切换：
 *    `TCLOUD_EFFECT_PROXY=1 npm run build:demo`
 *
 * ⚠️ 代理按**区域**分路径：验证页选了哪个区域，请求就落到对应的后端。
 *    `EFFECT_ENDPOINT_CN` / `EFFECT_ENDPOINT_GLOBAL` 可覆盖目标地址（联调时指到别处）。
 *    旧的 `/api/effect` 单一前缀仍保留，按中国大陆后端转发。
 */
const CN_UPSTREAM = process.env.EFFECT_ENDPOINT_CN || 'https://aieffect-cn-api.musiclibservice.com'
const GLOBAL_UPSTREAM =
  process.env.EFFECT_ENDPOINT_GLOBAL || 'https://aieffect-trtc-api.musiclibservice.com'

/** 路径 → { 区域名, 后端地址 }。key 不带结尾斜杠。 */
const PROXY_ROUTES = new Map([
  ['/api/effect/cn', { label: 'cn', upstream: CN_UPSTREAM }],
  ['/api/effect/global', { label: 'global', upstream: GLOBAL_UPSTREAM }],
  // 旧版单一前缀：没有区域信息，按默认区域（中国大陆）处理
  ['/api/effect', { label: 'cn(legacy)', upstream: process.env.EFFECT_ENDPOINT || CN_UPSTREAM }],
])

const server = createServer(async (req, res) => {
  // ---- 代理转发（POST）----
  const path = decodeURIComponent(new URL(req.url, 'http://localhost').pathname).replace(/\/$/, '')
  const route = PROXY_ROUTES.get(path)
  if (req.method === 'POST' && route) {
    try {
      const chunks = []
      for await (const c of req) chunks.push(c)
      const body = Buffer.concat(chunks)
      const up = await fetch(route.upstream + '/', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body,
      })
      const buf = Buffer.from(await up.arrayBuffer())
      res.writeHead(up.status, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' })
      res.end(buf)
      console.log(`  [proxy:${route.label}] ${up.status} ${Buffer.byteLength(buf)}B ← ${Buffer.byteLength(body)}B`)
    } catch (err) {
      const body = JSON.stringify({
        Response: {
          Error: { Code: 'InternalError', Message: `proxy failed: ${err?.message || err}` },
        },
      })
      res.writeHead(502, { 'Content-Type': 'application/json; charset=utf-8' })
      res.end(body)
    }
    return
  }

  try {
    const url = new URL(req.url, 'http://localhost')
    let rel = decodeURIComponent(url.pathname)
    if (rel === '/' || rel === '') rel = '/demo/index.html'
    if (DENY.has(rel)) {
      res.writeHead(403).end('forbidden')
      return
    }
    // ⚠️ 防目录穿越
    const target = join(root, normalize(rel).replace(/^(\.\.[/\\])+/, ''))
    if (!target.startsWith(root)) {
      res.writeHead(403).end('forbidden')
      return
    }
    const buf = await readFile(target)
    res.writeHead(200, {
      'Content-Type': MIME[extname(target)] || 'application/octet-stream',
      // ⚠️ 本地一律 no-store —— 改完刷新必须看到新行为
      'Cache-Control': 'no-store',
    })
    res.end(buf)
  } catch (err) {
    res.writeHead(err?.code === 'ENOENT' ? 404 : 500).end(String(err?.message || err))
  }
})

server.listen(PORT, '127.0.0.1', () => {
  console.log('')
  console.log(`  TCloudEffect V2 · 验证页：http://localhost:${PORT}/demo/index.html`)
  console.log(`  （静态根：${root}）`)
  console.log('')
})

if (!existsSync(join(root, 'demo', 'app.bundle.js'))) {
  console.warn('  ⚠ 还没打包：跑 npm run build:demo')
}
