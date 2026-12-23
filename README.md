# Kaze

Kaze is a lightweight Linux browser inspired by the quiet, focused design of Search.

## Download

The website and Linux package are in `site/`.

## Build

```sh
cd Linux/lite
RUSTUP_TOOLCHAIN=1.99.1 ./build.sh
```

Kaze uses GTK 3, JSON-GLib and WebKitGTK 4.1 from the host system. See `Linux/lite/README.md` for details.

## Website

The static landing page is in `site/`. The deployed site is available at:

https://kaze-browser-linux.cozylamp65536.chatgpt.site

## License

MIT. See `LICENSE`.
