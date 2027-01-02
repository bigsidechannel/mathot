---
name: mathot-release
description: Faz 4 paketleme, SHA256SUMS, lisans bildirimleri, Yörünge Lab ayrımı, CI/CD ve GitHub Pages sürüm hazırlığında kullan.
---

Referans: [Karar 006 bölüm 5–6](../../../docs/kararlar/006-profesyonel-studio.md) ve ayrıntılı kontrol listesi [references/checklist.md](references/checklist.md).

- **Tek platform paketi:** Yalnız Windows x64 `.zip`, Linux x64 `.tar.gz`, macOS arm64 `.dmg` ve tek `SHA256SUMS` kabul edilir (SDK + Studio + Player + veri + bildirimler; test kitleri yalnız CI'da).
- **Vitrin & lisans:** Vitrin oyunları `yorunge-lab` deposundadır; motor sürümüne gömülmez. Kök `LICENSE` MIT, `third_party/README.md` yalnız üçüncü taraf bildirimleridir.
- **Pages & onay:** Tek İngilizce Pages (rehber + Playground + Doxygen); `tests/test_docs_site.py`, `tests/test_docs_examples.py`, `lisans-kontrol.py`, `belge-kontrol.py` ve `progress_atlas.py --check` geçmeli. Gerçek GitHub Release yayını için ayrı kullanıcı onayı gerekir.
- **GitHub MCP takibi:** `melihbaha/mathot` ve `bigsidechannel/yorunge-lab` üzerindeki CI/CD (`windows-gpu.yml`, `macos.yml`, `docs-pages.yml`), tag ve Release durumunu tarayıcı veya `gh` CLI yerine doğrudan `github` MCP araçlarıyla kontrol et.
