---
name: mathot-release
description: Faz 4 paketleme, SHA256SUMS, lisans bildirimleri, Yörünge Lab ayrımı, CI/CD ve GitHub Pages sürüm hazırlığında kullan.
---

Depo kökünden [Karar 006 bölüm 5–6](../../../docs/kararlar/006-profesyonel-studio.md) ve [DALGA_KUYRUGU.md](../../../docs/DALGA_KUYRUGU.md) Faz 4 satırlarını referans al.

## 1. Tek Platform Paketi ve İzin Listesi
- Platform başına tek motor arşivi üret: Windows x64 `.zip`, Linux x64 `.tar.gz`, macOS arm64 `.dmg` ve tek `SHA256SUMS` dosyası.
- Her pakette SDK, Studio, Player, veri, bildirimler (`NOTICE`/lisanslar) ve gerekli çalışma zamanı bağımlılıkları birlikte yer alır; test kitleri yalnız CI'da kalır.
- Paketleme betikleri (`scripts/paketle-uygulamalar.sh`, `scripts/paketle-windows-editor.py`) ortak dosya listesine bağlı kalmalı; eksik, fazla veya yanlış sürümlü çıktı reddedilir.

## 2. Vitrin Oyunları ve Lisans Hijyeni
- Star Courier, Sky Jumper ve Nova Swarm `yorunge-lab` deposuna aittir; motor sürümlerine gömülmez, yalnız `README.md` ve Hub'dan bağlantı verilir.
- Kök `LICENSE` MIT'tir; `third_party/README.md` yalnızca üçüncü taraf bildirimlerini taşır.
- Her paket/lisans değişikliğinde doğrula:

```bash
python3 scripts/lisans-kontrol.py --repo
python3 scripts/belge-kontrol.py
python3 scripts/progress_atlas.py --check
```

## 3. GitHub Pages ve Yayın Kapısı
- Tek İngilizce Pages sitesi (`tools/build_docs_site.py`, `tools/docs_catalog.py`, `.github/workflows/docs-pages.yml`): rehberler, Playground ve Doxygen API birleştirilir, eski bağlantılar yönlendirilir.
- `tests/test_docs_site.py` ve `tests/test_docs_examples.py` geçmeden teslim kapatılmaz.
- Eski sürümlere dokunma; gerçek GitHub Release yayını için mutlaka ayrı kullanıcı onayı al.
