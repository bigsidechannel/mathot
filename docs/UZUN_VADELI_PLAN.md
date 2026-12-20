# mathot uzun vadeli geliştirme planı

Bu tablo ilk uygulamaların hangi sürümlerde eklendiğini özetler.
[Editör kabul durumu](EDITOR_PLANI.md) ve GitHub yorumları iş akışı
bazında esas alınır. Çekirdek CI, görsel editörün uçtan uca testini
ve gerçek Windows GPU denemesini kapsamaz.

| Aşama | Gerçekleşen Sürüm | Durum | Kapsam |
|---|---|---|---|
| Aşama 1 | `v1.10.0` | Tamamlandı | Editör mimarisi (`#38`), proje oluşturma/açma (`#39`), sürümlü atomik sahne kaydı (`#40`) |
| Aşama 2 | `v1.11.0` | Kısmi | Varlık tarayıcısı (`#41`), sahne seçimi (`#42`), hiyerarşi/özellik eşleştirme (`#43`), Undo/Redo (`#44`) |
| Aşama 3–4 | `v1.12.0` | Kısmi | İzole oynatılabilir önizleme (`#45–#47`), animasyon zaman çizelgesi ve karo/çarpışma tuvali (`#48–#50`) |
| Aşama 5–6 | `v1.13.0` | Kısmi | Kodsuz görsel davranış kural motoru (`#51–#53`), dışa aktarım manifesti ve otomatik kayıt/kurtarma (`#54–#57`) |
| Aşama 7–8 | `v1.14.0` | Uygulama mevcut | 2D dinamik ışık/gölge, 2D iskelet, zengin metin, OBB/SAT, 2D raycast, A* yol bulma ve davranış ağacı |
| Aşama 9–10 | `v1.15.0` | Uygulama mevcut | Adım sınırlı baytkod betik VM'i, içerik özeti tabanlı hot-reload, deterministik tekrar oynatma ve ağ benzetimi |
| Aşama 11 | `v1.16.0` | Uygulama mevcut | 3B matematik (`MtVec3`/`MtMat4`/`MtQuat`/`MtCamera3`), 3B fizik/raycast ve 3B sahne grafiği / glTF 2.0 `.glb` |
| Aşama 12 | `v1.17.0` | Uygulama mevcut | Uzamsal ses/DSP mikseri, yerelleştirme (`i18n`) ve erişilebilirlik profilleri (`accessibility`) |
