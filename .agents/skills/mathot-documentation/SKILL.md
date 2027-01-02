---
name: mathot-documentation
description: Mathot sürüm, mimari karar, devir, README, GitHub Pages ve teknik belge güncellemelerinde kullan.
---

Depo kökünden [rehberi](../../../docs/README.md) ve [ilgili kaynağı](../../../docs/DURUM.md) aç.

- **Dil sınırı:** Kullanıcıya dönük tüm dış yüzeyler (`README.md`, `apps/studio/README.md`, GitHub Pages rehberleri, sürüm notları, `include/mathot/*.h` Doxygen yorumları) **%100 İngilizce** olur. Türkçe yalnızca iç takip ve mühendislik belgelerinde (`docs/DURUM.md`, `docs/DALGA_KUYRUGU.md`, `docs/kararlar/`, `docs/atlas/*`) kalır.
- **İngilizce yüzey sızıntı kontrolü:** Dış yüzey dosyalarını teslim etmeden önce Türkçe kelime, iç faz/dalga kimliği (`D16.x`, `GH-01.x`) veya yerel yol kalmadığını tarayıp doğrula.
- İç ilerleme grafiklerini (`docs/atlas/*.svg`) ve geliştirme paketi sayaçlarını public `README.md` içine koyma; bunlar `docs/` altında yaşar.
- İlk güncel devir bölümünü tarihsel kayıtlardan ayır. Açık iş, yerel değişiklik, doğrulanan sürüm ve bekleyen platformu ayrı yaz. Kalıcı kararları `docs/kararlar/` dizinine bağla. Sohbet, kişisel yollar (`build-night-normal` vb.) ve gizli değerleri belgeye taşıma.
- Sürüm adayını yayımlanmış sürüm gibi yazma.

Doğrulama komutları:

```bash
python3 scripts/belge-kontrol.py
python3 scripts/progress_atlas.py --check
```

Canlı iş doğrulaması için `belge-kontrol.py --canli` kullan.
