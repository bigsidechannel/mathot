---
name: mathot-performance
description: Mathot CPU, kare süresi veya sahne ölçeklenmesini ölçmek ve iyileştirmek için kullan.
---

Depo kökünden [rehberi](../../../docs/PERFORMANS.md) ve [ilgili kaynağı](../../../tests/editor_scale.c) aç.

Aynı derleyici, optimizasyon, veri ve sürücüyle önceki ve yeni kodu dönüşümlü ölç. Sahne işlemleri için editor.editor_scale, kareler için scripts/studyo-kare-olcum.py kullan. Simülasyon ve çizimi sunum beklemesinden ayır.

Kare özeti ve çıktı eşliğini doğrula. Ölçüm sayısı, ortanca, birim ve ortamı kaydet. Tek CPU örneğinden FPS veya tüm projeye hız oranı çıkarma.
