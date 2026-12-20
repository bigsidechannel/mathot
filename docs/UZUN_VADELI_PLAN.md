# mathot uzun vadeli geliştirme planı

Bu belge, onaylanan 1.x çekirdek dönemi (`v1.0.0–v1.9.0`) ve görsel 2D
editör aşamaları ([EDITOR_PLANI.md](EDITOR_PLANI.md), `#38–#57`) sonrasındaki
motor genişleme hedeflerini özetler. Her aşama 1.x C23 kaynak uyumluluğunu
korur, bağımsız testler, ASan/UBSan, `clang-tidy`, Linux/Windows CI ve
GitHub Release arşivleriyle doğrulanır.

| Aşama | Hedef Sürüm | Kapsam |
|---|---|---|
| Aşama 1 | `v1.10.0` | Editör mimarisi (`#38`), proje oluşturma/açma (`#39`), sürümlü atomik sahne kaydı (`#40`) |
| Aşama 2 | `v1.11.0` | Varlık tarayıcısı (`#41`), sahne seçimi (`#42`), hiyerarşi/özellik eşleştirme (`#43`), Undo/Redo (`#44`) |
| Aşama 3 | `v1.12.0` | İzole düzenleme/oynatma ayrımı (`#45`), kaynak tanı raporu (`#46`), önizleme tutarlılığı (`#47`) |
| Aşama 4 | `v1.13.0` | Animasyon zaman çizelgesi (`#48`), harita/çarpışma boyama (`#49`), parçacık/ses/UI araçları (`#50`) |
| Aşama 5 | `v1.14.0` | Görsel davranış modeli (`#51`), girdi/temas/zamanlayıcı olayları (`#52`), kodsuz 2D örnek (`#53`) |
| Aşama 6 | `v1.15.0` | Taşınabilir dışa aktarım (`#54`), otomatik kayıt ve kurtarma (`#55`), editör profili (`#56–#57`) |
| Aşama 7 | `v1.16.0` | 2D dinamik ışıklandırma/gölge görünürlüğü, 2D iskelet animasyonu, zengin metin satır kırma |
| Aşama 8 | `v1.17.0` | 2D OBB/SAT çarpışma, raycast, spatial hash, A* yol bulma, FSM ve davranış ağacı |
| Aşama 9 | `v1.18.0` | Gömülü C23 betik/baytkod VM'i, canlı yenileme (hot-reload) ve sürümlü mod manifesti |
| Aşama 10 | `v1.19.0` | Deterministik girdi kaydı/tekrar oynatma (replay) ve gecikme/kayıp simülasyonlu ağ eşitleme |
| Aşama 11 | `v1.20.0` | 3D matematik (`MtVec3`/`MtMat4`/`MtQuat`), 3D fizik/raycast ve 3D sahne grafı / glTF 2.0 |
| Aşama 12 | `v1.21.0` | Konumsal ses/DSP mikseri, yerelleştirme (i18n), erişilebilirlik profilleri ve Yörünge Lab v1.0 |
