# Example page

A minimal page that **runs the whole chain**: join + publish → create the effect task →
subscribe to the composite result → hang up.

> ⚠️ **Do not double-click `index.html`.** Browsers block module scripts under `file://`, so the
> page will not work (and shows no error). Start the static server below and open it over
> `http://localhost:...` instead.

```bash
node serve.mjs               # → http://localhost:5183/demo/index.html
PORT=8080 node serve.mjs     # different port
```

The top-right corner switches between Chinese and English (it defaults to the browser
language; use `?lang=zh` / `?lang=en` to pin it).

1. Fill in **TRTC App ID**, **SecretKey**, and an editing requirement (**prompt** or a preset
   scenario); reference images are optional (0–2 http(s) URLs with `editing_vu_v2`, 1 on the legacy
   and XX models). The model picker offers `editing_vu_v2` / `editing_vu_v1` / `editing_xx_2_2`:
   the XX model has no prompt enhancement and sends WxH pixel-pair resolutions in the captured
   orientation. Leave the room ID empty to generate one.
   (leave the room ID empty and it is generated for you)
2. Click "Create & connect"
3. Watch the event log; once the composite result shows up, click "Hang up" —
   **hanging up is what stops billing**

⚠️ Dependencies: the TRTC SDK is loaded from a CDN (needs internet access) and the page needs
camera permission (it captures 1280×720). The SecretKey is used **only in your browser** to
sign two userSigs; it is not uploaded anywhere.

## Files

| File | Contents |
|---|---|
| `index.html` / `styles.css` | The page |
| `app.bundle.js` | The bundle the page loads |
| `trtc-sign.js` | Signs the TRTC userSig in the browser |
| `i18n.js` | Chinese/English strings and the language switch (the Chinese source text is the key) |
| `config.js` | Default config: fill it in and the page starts pre-filled (**the inputs stay editable**) |
| `serve.mjs` | The minimal static server shipped with the package |

Changing only the defaults does not require a rebuild — edit `config.js`, or just type into
the inputs on the page.
