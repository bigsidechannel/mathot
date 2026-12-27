---
name: mathot-vulkan
description: Mathot Vulkan aygıtı, swapchain, sunum veya doku ömrünü değiştirirken kullan.
---

Depo kökünden [rehberi](../../../src/renderer/README.md) ve [ilgili kaynağı](../../../src/renderer/vulkan/present.c) aç.

Aygıt ve yüzey sahipliğini device.c ile internal.h üzerinden izle. Gönderim öncesi hatalar, yüzey yenileme, küçültme ve geri açmada bekleyen fence ve görüntü sahiplerini kontrol et. Sistem sürücüsünü motor çıktısından ayır.

GPU testleri açık dizinde ctest --test-dir build-night-sanitize -L gpu -j1 --output-on-failure çalıştır. Wayland ve X11 sonuçlarını ayrı kaydet. Modül adları kayıpsa docs/DERSLER.md içindeki dlclose kaydına bak.
