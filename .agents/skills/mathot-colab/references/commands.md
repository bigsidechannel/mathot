# Mathot Colab Komut Referansı

## CPU Profilleri (Başsız Çekirdek & Sanitizer)
Tek profil seçip çalıştır (`--output-on-failure` ile kısa çıktı tut):

```bash
bash scripts/colab.sh debug
bash scripts/colab.sh asan
bash scripts/colab.sh ubsan
bash scripts/colab.sh release
```

## Grafik / Vulkan (Xvfb + Openbox + llvmpipe)
```bash
export SDL_VIDEO_DRIVER=x11 SDL_AUDIO_DRIVER=dummy LP_NUM_THREADS=2
cmake --build build-night-normal -j1
xvfb-run -a -s "-screen 0 1440x900x24" bash -c '
  openbox >/tmp/mathot-wm.log 2>&1 &
  wm=$!
  trap "kill $wm || true" EXIT
  ctest --test-dir build-night-normal -j1 --no-tests=error --output-on-failure
'
```

- ASan/LSan grafik geçişinde `LSAN_OPTIONS=suppressions=$PWD/cmake/lsan.supp` ekle.
- Oturum kapatma: `colab sessions` → `colab stop -s <oturum>` (sonuç `0` açık oturum).
