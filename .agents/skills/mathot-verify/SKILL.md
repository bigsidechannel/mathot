---
name: mathot-verify
description: Mathot tesliminde uygulamayı kabul koşullarıyla karşılaştırıp kanıt toplarken kullan.
---

Depo kökünden [rehberi](../../../docs/KABUL_KRITERLERI.md) ve [ilgili kaynağı](../../../docs/DURUM.md) aç.

İddiaları tek tek komut ve gerçek çıktıyla eşleştir. Yeni dosyalar ve çalışma ağacı farkını dahil et. Arayüz değişiminde iki boyutu, kalıcı veride yeni süreçte açmayı ve hata temizliğini sına.

Her maddeyi geçti, kaldı veya sınanmadı olarak kaydet. Yerel testleri uzak CI ile karıştırma. Yetkili teslim sonrasında bash scripts/senkron-kontrol.sh ile uzak durumu ayrıca doğrula.
