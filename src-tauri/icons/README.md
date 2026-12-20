# Icons

Empty on purpose — no source artwork exists for ARKdown yet.

Once you have a 1024x1024 (or larger) square source PNG, generate the
full icon set referenced by `tauri.conf.json` with:

```sh
cargo tauri icon path/to/source-icon.png
```

This populates this directory with every size/format Tauri's bundler
expects per platform (`32x32.png`, `128x128.png`, `128x128@2x.png`,
`icon.icns` for macOS, `icon.ico` for Windows, plus the Android
mipmap/adaptive-icon set under `gen/android/` once that's initialized).
