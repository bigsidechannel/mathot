# Mathot 2.1 → 3.0+ hedef kapsamı

01.01.2027 · 20 alan · 37/180 (%20,6) · 143 hedefte tamamlanmış paket kaydı yok.

[Hedef tanımları](../GELECEK_HEDEFLERI.md) · [Paket kanıtları](../DALGA_KUYRUGU.md) · [Hesap yöntemi](README.md)

Paket sütunu tüm bağlantıları içerir. Kapsam için en az bir tamamlanmış paket yeterlidir. Tam kabul ayrıca değerlendirilir.

## 01 · Yeni Nesil Vulkan 2D Render Boru Hattı ve GPU Işıklandırma (2/10)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-01.01 | Bildirimli 2D Render Graph (MtRenderGraph2D) | — | Planlandı |
| GH-01.02 | Bindless Sprite & Dolaylı Çizim (vkCmdDrawIndexedIndirect) | — | Planlandı |
| GH-01.03 | SDF + Jump-Flooding (JFA) Yumuşak 2D Gölgeler | — | Planlandı |
| GH-01.04 | PBR-2D Normal, Pürüzlülük ve Emisyon Haritaları | — | Planlandı |
| GH-01.05 | HDR16F Çizim ve Sinematik 2D Post-Processing Zinciri | — | Planlandı |
| GH-01.06 | 2D Kırılma, Su Yansıması ve Bozulma Katmanı (Refraction & Distortion) | — | Planlandı |
| GH-01.07 | Canlı SPIR-V Özel Kullanıcı Materyalleri (MtMaterial2D) | — | Planlandı |
| GH-01.08 | Dinamik GPU Mega-Atlas ve Sıkıştırılmış Doku Akışı | — | Planlandı |
| GH-01.09 | Alt-Piksel Titremesiz (Jitter-Free) Çoklu Çözünürlük ve VRR Sunumu | D16.6 | Teslim var |
| GH-01.10 | Doku bazında ölçekleme ve mip zinciri | D16.1, D16.2, D16.3, D16.4, D16.5, D16.6, D16.7 | Teslim var |

## 02 · İleri 2D İskelet, Deformasyon ve Prosedürel Animasyon (0/9)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-02.01 | Hiyerarşik 2D İskelet Çekirdeği (MtSkeleton2D) | — | Planlandı |
| GH-02.02 | Ağırlıklı 2D Üçgen Ağ Deformasyonu (2D Skinned Mesh) | — | Planlandı |
| GH-02.03 | 2D Ters Kinematik (Two-Bone & FABRIK IK) Çözücüsü | — | Planlandı |
| GH-02.04 | Çok Katmanlı Animasyon Durum Makinesi ve 1D/2D Blend Space | — | Planlandı |
| GH-02.05 | Studio Görsel Dope Sheet ve Bezier Eğri Düzenleyicisi | — | Planlandı |
| GH-02.06 | Prosedürel İkincil Hareket (Verlet Yay Zincirleri) | — | Planlandı |
| GH-02.07 | Hacim Koruyucu Squash & Stretch ve Darbe İfadesi | — | Planlandı |
| GH-02.08 | Açık İskelet ve Piksel Sanatı İçe Aktarıcıları | — | Planlandı |
| GH-02.09 | Kalabalık Sahne Animasyon LOD ve GPU Örnekleme (Instanced Pose) | — | Planlandı |

## 03 · Yüksek Hassasiyetli 2D Fizik, Eklemler, Akışkan ve Yıkılabilir Dünya (0/9)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-03.01 | Tam Kısıt ve Eklem Çözücüsü (Sequential Impulse + Warm Starting) | — | Planlandı |
| GH-03.02 | XPBD / Verlet Halat, Zincir ve Kanca (Grappling Hook) Sistemi | — | Planlandı |
| GH-03.03 | Üretim Sınıfı 2D Karakter Kontrolcüsü (MtCharacterController2D) | — | Planlandı |
| GH-03.04 | Çapraz Mimari Bit-Deterministik Fizik Kipi (MT_PHYSICS2_DETERMINISTIC) | — | Planlandı |
| GH-03.05 | Gerçek Zamanlı Poligon Kesme ve Yıkılabilir 2D Dünya | — | Planlandı |
| GH-03.06 | 2D Yumuşak Cisim (Soft-Body) ve Basınçlı Jöle Fiziği | — | Planlandı |
| GH-03.07 | 2D Sıvı, Su Yüzeyi Dalgaları ve Kaldırma Kuvveti (Buoyancy) | — | Planlandı |
| GH-03.08 | Dönen Konveks/Konkav Çokgenler İçin İkili TOI Swept CCD | — | Planlandı |
| GH-03.09 | Dinamik BVH + Uzamsal Hash Hibrit Broad-Phase ve Uyku Adaları | — | Planlandı |

## 04 · Büyük Ölçekli Dünya, Otomatik Döşeme (Auto-Tiling) ve Prosedürel Üretim (7/9)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-04.01 | 16/47-Bit Blob Auto-Tiling ve Wang Karo Kural Motoru | D10.1 | Teslim var |
| GH-04.02 | İzometrik, Elmas, Altıgen (Hexagonal) ve Kademeli Izgara Desteği | D10.1 | Teslim var |
| GH-04.03 | Karodan Otomatik Birleşik Çarpışma Poligonu Üretimi | D10.1 | Teslim var |
| GH-04.04 | Sonsuz / Açık Dünya Yığın Akışı (MtWorldStreamer2D) | — | Planlandı |
| GH-04.05 | 2D Spline Arazi Şeritleri (Ferr2D / SpriteShape Tarzı) | — | Planlandı |
| GH-04.06 | Çok Katmanlı Derinlik, Parallax ve Kamera Bölge Tetikleyicileri | D12.1 | Teslim var |
| GH-04.07 | Yerleşik Prosedürel Dünya Üretim Kütüphanesi (MtProcGen2D) | D10.5 | Teslim var |
| GH-04.08 | LDtk (.ldtk) ve Tiled (.tmj / .tsx) Doğrudan İçe Aktarıcı ve Canlı İzleyici | D10.5 | Teslim var |
| GH-04.09 | Harita Üstü Veri Katmanları (IntGrid / Isı Haritaları) | D12.1 | Teslim var |

## 05 · Veri Yönelimli ECS Çekirdeği, Bellek Mimarisi ve Çok İş Parçacıklı İş Çizelgeleyici (0/9)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-05.01 | Saf C23 Arketip + SoA (Structure-of-Arrays) ECS (MtWorldECS) | — | Planlandı |
| GH-05.02 | Sıfır Tahsisli Sorgu Motoru ve Değişim İzleme | — | Planlandı |
| GH-05.03 | Ertelenmiş Komut Tamponları (MtEcsCommandBuffer) | — | Planlandı |
| GH-05.04 | Sahne Ağacı (MtEditorNode) ↔ MtWorldECS Çift Yönlü Köprüsü | — | Planlandı |
| GH-05.05 | Derin İç İçe Prefab ve Varyant Miras Sistemi | — | Planlandı |
| GH-05.06 | İş Çalan (Work-Stealing) DAG Görev Grafiği (MtJobGraph) | — | Planlandı |
| GH-05.07 | Sistem Veri Yarışı (Data-Race) Doğrulayıcısı | — | Planlandı |
| GH-05.08 | Çapraz Platform SIMD Soyutlaması (MtSimd4f) | — | Planlandı |
| GH-05.09 | Hiyerarşik Bellek Bütçesi Kotaları ve Parçalanma Denetçisi | — | Planlandı |

## 06 · Mathot Script 2.0, Yerleşik Kod/Betik Düzenleyici ve C23 Hot-Reload Ekosistemi (11/11)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-06.01 | Kayıt Tabanlı (Register-Based) Sıkı Tipli script_vm 2.0 | D10.2 | Teslim var |
| GH-06.02 | Birinci Sınıf Korutinler, Zamanlayıcılar ve Sinyal Bekleme | D10.2 | Teslim var |
| GH-06.03 | Studio İçi Yerleşik Hafif Betik Düzenleyici Sekmesi | D10.4 | Teslim var |
| GH-06.04 | Tıklanabilir Tanılama ve Canlı Betik Hata Ayıklayıcı (Debugger) | D10.4 | Teslim var |
| GH-06.05 | Language Server Protocol (mathot_cli.py lsp) Sunucusu | D12.2 | Teslim var |
| GH-06.06 | mtscript -> C23 AOT (Ahead-of-Time) Derleyici | D12.3, D13.1 | Teslim var |
| GH-06.07 | mathot_sdk2d.h ABI v2 ve Şema Göçlü C23 Hot-Reload | D14.1 | Teslim var |
| GH-06.08 | Kodsuz Rules (mathot-rules-v2) ↔ Betik Köprüsü | D12.2, D15.4 | Teslim var |
| GH-06.09 | Güvenli Kum Havuzu (Deterministic Sandbox) Kotaları | D10.2 | Teslim var |
| GH-06.10 | Oyundan bağımsız değişken, olay ve kural modeli | D15.1, D15.2, D15.3, D15.4, D15.5, D15.6, D15.7, D15.8, D17.7 | Teslim var |
| GH-06.11 | Public C23 SDK pencere, girdi ve eylem ergonomisi | D19.1, D19.2, D19.3, D19.4, D19.7 | Teslim var |

## 07 · Mathot Studio 3.0 — Profesyonel Üretim Ortamı ve Kullanıcı Deneyimi (4/11)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-07.01 | Project Hub (Karşılama ve Şablon Merkezi) | D10.3, D17.1 | Teslim var |
| GH-07.02 | Yerleştirilebilir (Docking) Çalışma Alanları ve Çoklu Monitör | — | Planlandı |
| GH-07.03 | Ctrl+K Evrensel Komut Paleti ve Bulanık Arama (Fuzzy Finder) | D10.4 | Teslim var |
| GH-07.04 | Yerleşik Sprite, 9-Slice, Pivot ve Hitbox Atölyesi | — | Planlandı |
| GH-07.05 | Görsel Ara Sahne ve Zaman Çizelgesi Kurgulayıcısı (Cutscene Sequencer) | — | Planlandı |
| GH-07.06 | Akıllı Cetveller, Hizalama Rehberleri ve Çoklu Sahne Dünya Görünümü | — | Planlandı |
| GH-07.07 | C23 Studio Eklenti (Plugin) Mimarisi (MtStudioPluginApi) | — | Planlandı |
| GH-07.08 | Git Dostu Sahne Birleştirme (scene-diff / scene-merge) ve WAL Çökme Kurtarma | — | Planlandı |
| GH-07.09 | Etkileşimli Editör İçi Öğretici Turlar (Interactive Tours) | — | Planlandı |
| GH-07.10 | Sahne yüklemeden çalışan Hub ve boş şablon | D17.1, D17.2 | Teslim var |
| GH-07.11 | Studio panel düzeni ve kural düzenleme | D17.3, D17.4, D17.5, D17.6, D17.7, D17.8, D17.9, D17.10, D17.11 | Teslim var |

## 08 · Etkileşimli Ses Motoru, Müzik Durum Sistemi ve Saf C23 DSP (0/9)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-08.01 | Olay Tabanlı Ses Konteynerleri (Random / Sequence / Switch / Blend) | — | Planlandı |
| GH-08.02 | Ölçü ve Vuruş Kilitli Uyarlanabilir Müzik (Interactive Music Engine) | — | Planlandı |
| GH-08.03 | Saf C23 Gerçek Zamanlı DSP Efekt Zinciri | — | Planlandı |
| GH-08.04 | Otomatik Sidechain Ducking ve Akıllı Ses Önceliklendirme | — | Planlandı |
| GH-08.05 | 2D Geometri Tabanlı Ses Oklüzyonu, Yayılım ve Doppler | — | Planlandı |
| GH-08.06 | Studio Canlı Ses Mikseri, Spektrum ve LUFS Ölçer | — | Planlandı |
| GH-08.07 | Düşük Bellekli Akış Çözücüleri (Opus / Ogg Vorbis / QOA) | — | Planlandı |
| GH-08.08 | Prosedürel Ses Efekti Sentezleyici (MtSynthSfx) | — | Planlandı |
| GH-08.09 | Rollback ve Geri Sarma Uyumlu Deterministik Ses Durumu | — | Planlandı |

## 09 · Deterministik Rollback Netcode ve Çok Oyunculu (Multiplayer) Altyapı (0/9)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-09.01 | GGPO Sınıfı Deterministik Rollback Oturumu (MtRollbackSession) | — | Planlandı |
| GH-09.02 | Grafiksiz Yetkili Sunucu (Headless Dedicated Server) | — | Planlandı |
| GH-09.03 | İstemci Tahmini, Sunucu Uzlaştırması ve Varlık Ara Değerlemesi | — | Planlandı |
| GH-09.04 | Özel Oyun UDP + WebRTC/WebSocket Çapraz Taşıyıcısı (MtNetTransport) | — | Planlandı |
| GH-09.05 | Otomatik Desync Dedektörü ve İkili Durum Farkı (State Diff) Tanılayıcısı | — | Planlandı |
| GH-09.06 | NAT Delme, Röle, Lobi ve Oda Kodu Altyapısı | — | Planlandı |
| GH-09.07 | Yerel + Çevrimiçi Hibrit Couch Co-op Oturum Yöneticisi | — | Planlandı |
| GH-09.08 | Studio İçi Ağ Koşulları Simülatörü ve Çoklu Örnek (Multi-Instance) Başlatıcı | — | Planlandı |
| GH-09.09 | İzleyici Kipi (Spectator Stream) ve Doğrulanabilir Liderlik Tekrarları | — | Planlandı |

## 10 · Oyun Yapay Zekâsı, Kalabalık Yönlendirme, Anlatı ve Diyalog Sistemleri (0/9)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-10.01 | Hiyerarşik A* (HPA*) ve Jump Point Search (JPS) Hızlandırıcısı | — | Planlandı |
| GH-10.02 | 2D Platformer Yerçekimli Navigasyon Grafiği (MtPlatformNav2D) | — | Planlandı |
| GH-10.03 | Akış Alanları (Flow Fields) ve ORCA Çarpışmasız Kalabalık Hareketi | — | Planlandı |
| GH-10.04 | Utility AI (Puanlayıcı Karar Motoru) ve GOAP Planlayıcı | — | Planlandı |
| GH-10.05 | 2D Görüş Konisi, Ses Yayılımı ve Taktik Etki Haritaları (MtPerception2D) | — | Planlandı |
| GH-10.06 | Dallanan Diyalog, Anlatı ve Görev Grafiği (MtDialogueGraph) | — | Planlandı |
| GH-10.07 | Studio Görsel AI & Diyalog İzleyici (Live Brain Inspector) | — | Planlandı |
| GH-10.08 | Düşman Dalga, Spawn ve Tempo Yönetmeni (MtEncounterDirector) | — | Planlandı |
| GH-10.09 | Geri Sarılabilir ve Kaydedilebilir AI Durumu | — | Planlandı |

## 11 · Oyun İçi UI Çerçevesi, Vektör/MSDF Tipografi, Erişilebilirlik ve Uluslararasılaştırma (3/10)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-11.01 | Esnek Kutu Düzenleyici Oyun UI Çerçevesi (MtGameUi 2.0) | — | Planlandı |
| GH-11.02 | Zengin Hazır Oyun Bileşenleri ve Veri Bağlama | D15.5 | Teslim var |
| GH-11.03 | Çok Kanallı MSDF + Dinamik Unicode Glif Atlası | — | Planlandı |
| GH-11.04 | Küresel Tipografi, BiDi (Sağdan Sola) ve Zengin Metin Etiketleri | — | Planlandı |
| GH-11.05 | Dinamik Girdi İkonu Değiştirme (Auto Input Prompts) | — | Planlandı |
| GH-11.06 | UI Geçiş Animasyonları ve Ses Bağlantıları | — | Planlandı |
| GH-11.07 | Evrensel Oyun Erişilebilirliği (a11y 2.0) | — | Planlandı |
| GH-11.08 | Üretim Sınıfı Yerelleştirme (i18n 2.0) | — | Planlandı |
| GH-11.09 | Studio Görsel UI Tasarımcısı ve Çözünürlük Simülatörü | D17.8 | Teslim var |
| GH-11.10 | Özel font yükleme ve çizim API'si | D19.5, D19.6, D19.7 | Teslim var |

## 12 · GPU Parçacık Sistemleri, 2D Görsel Efektler (VFX) ve Akışkan Şeritler (0/8)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-12.01 | Vulkan Compute GPU Parçacık Simülatörü (MtGpuParticles2D) | — | Planlandı |
| GH-12.02 | 2D SDF Sahne Çarpışmalı Parçacıklar ve Alt-Yayıcılar (Sub-Emitters) | — | Planlandı |
| GH-12.03 | 2D Şerit, Kılıç İzi ve Lazer Çizici (MtRibbon2D) | — | Planlandı |
| GH-12.04 | Kalıcı Sahne Çıkartmaları ve Yüzey İzleri (MtDecalLayer2D) | — | Planlandı |
| GH-12.05 | 2D Ortam ve Hava Durumu Sistemleri | — | Planlandı |
| GH-12.06 | Flipbook + Hareket Vektörü (Motion-Vector) Duman/Ateş Harmanlama | — | Planlandı |
| GH-12.07 | Studio Gerçek Zamanlı VFX Düzenleyici | — | Planlandı |
| GH-12.08 | soft2d ve Düşük Güçlü Cihaz Otomatik VFX Ölçekleme | — | Planlandı |

## 13 · Evrensel Çoklu Platform Yayınlama — Web, Mobil, El Konsolları ve Mağaza Entegrasyonları (1/10)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-13.01 | Önceden Derlenmiş Dışa Aktarım Şablonları (Export Templates) ve Tek Tıkla Yayın Sihirbazı | — | Planlandı |
| GH-13.02 | Evrensel Studio Projesi → WebAssembly / Itch.io Paketleme | — | Planlandı |
| GH-13.03 | WebGPU + WASM SIMD128 + IndexedDB Modern Web Çalışma Zamanı | — | Planlandı |
| GH-13.04 | Android (NDK + Vulkan 1.3 / GLES3 Yedekli APK & Play Store AAB) | — | Planlandı |
| GH-13.05 | iOS ve iPadOS (MoltenVK / Metal Paket Üretici) | — | Planlandı |
| GH-13.06 | macOS Universal Binary (arm64 + x86_64 .app & .dmg) | — | Planlandı |
| GH-13.07 | Linux Taşınabilir Dağıtım ve Steam Deck "Verified" Standardı | — | Planlandı |
| GH-13.08 | İsteğe Bağlı Saf C Mağaza Köprüsü (MtStoreApi — Steamworks / GOG / Epic) | — | Planlandı |
| GH-13.09 | Konsol Donanım Soyutlama Katmanı (MtPlatformHal) | — | Planlandı |
| GH-13.10 | Her masaüstü sistemi için tek motor dağıtımı | D18.1, D18.2, D18.3, D18.4, D18.5, D18.6, D18.10, D18.13 | Teslim var |

## 14 · Varlık Boru Hattı (Asset Pipeline 2.0), Sıkıştırılmış `.pak v2` ve Modlama Desteği (1/8)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-14.01 | İçerik Adresli Artımlı Varlık Pişirici (MtAssetCooker) | — | Planlandı |
| GH-14.02 | Otomatik Atlas Paketleme, Şeffaf Kenar Kırpma ve Piksel Kanaması (Pixel Extrusion) | D16.4 | Teslim var |
| GH-14.03 | .pak v2 Blok Sıkıştırmalı ve Bellek Eşlemeli Arşiv Biçimi | — | Planlandı |
| GH-14.04 | Katmanlı Sanal Dosya Sistemi (VFS — Yama, DLC ve Mod Önceliği) | — | Planlandı |
| GH-14.05 | Ed25519 Paket Bütünlük İmzası ve Bozulma Koruması | — | Planlandı |
| GH-14.06 | Birinci Sınıf Güvenli Oyun Modlama (Modding) Çerçevesi | — | Planlandı |
| GH-14.07 | Kullanılmayan Varlık Süpürücü ve Boyut Bütçesi Analizörü | — | Planlandı |
| GH-14.08 | Üçüncü Parti Lisans ve Atıf Otomasyonu 2.0 | — | Planlandı |

## 15 · Gözlemlenebilirlik, Canlı Telemetri, Zaman Yolculuklu Hata Ayıklama ve Profilleme (0/8)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-15.01 | Studio Yerleşik CPU + Vulkan GPU Kare Profilleyicisi (Flamegraph) | — | Planlandı |
| GH-15.02 | Zaman Yolculuklu Hata Ayıklama (Time-Travel Frame Scrubbing) | — | Planlandı |
| GH-15.03 | Görsel Çizim Hata Ayıklama Modları (Overdraw, Batch Break, Light/Collider Heatmap) | — | Planlandı |
| GH-15.04 | Canlı Bellek ve Havuz Doluluk Gösterge Paneli | — | Planlandı |
| GH-15.05 | Ağ Üzerinden Uzak Cihaz Telemetrisi ve Canlı Parametre Ayarı | — | Planlandı |
| GH-15.06 | Otomatik Tekrar Üretilebilir Çökme / Hata Kapsülü (repro-bundle.zip) | — | Planlandı |
| GH-15.07 | Oyun İçi Geliştirici Konsolu 2.0 (~ Tuşu) | — | Planlandı |
| GH-15.08 | Karşılaştırmalı Profil Farkı (mathot_cli.py profile-diff) | — | Planlandı |

## 16 · Otomatik Kalite Güvencesi, Fuzzing, Biçimsel Sağlamlık ve Performans Kapıları (1/8)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-16.01 | Sürekli Ayrıştırıcı ve Baytkod Fuzzing Korpusu (LibFuzzer) | — | Planlandı |
| GH-16.02 | Otonom Oyun Oynayan Test Botları (Headless Gameplay Bots) | — | Planlandı |
| GH-16.03 | Çapraz Çizici Algısal Altın Görüntü Eşliği (soft2d ↔ Lavapipe ↔ Fiziksel GPU) | D16.7 | Teslim var |
| GH-16.04 | Otomatik Performans Gerileme Bekçisi (CI Benchmark Gate) | — | Planlandı |
| GH-16.05 | ThreadSanitizer (TSan) ve MemorySanitizer (MSan) CI Matrisi | — | Planlandı |
| GH-16.06 | Özellik Tabanlı (Property-Based) ve Durum Makinesi Rastgele Testleri | — | Planlandı |
| GH-16.07 | Hata Enjeksiyonu (Fault Injection — OOM & Disk Dolu Simülasyonu) | — | Planlandı |
| GH-16.08 | 72 Saatlik Kararlılık (Soak) ve Sıcak Yeniden Yükleme Dayanıklılık Sertifikası | — | Planlandı |

## 17 · Yapay Zekâ Destekli Yerel Üretim Araçları ve Ajan Dostu (Agent-Native) Motor Mimarisi (2/8)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-17.01 | Yerleşik MCP (Model Context Protocol) ve JSON-RPC Sunucusu (mathot_cli.py mcp) | — | Planlandı |
| GH-17.02 | Atomik ve Şemalı Sahne İşlem Dili (mathot_cli.py scene apply) | D10.6 | Teslim var |
| GH-17.03 | Başsız Görsel ve Anlamsal Doğrulama Çıktısı (--inspect-frame-json) | — | Planlandı |
| GH-17.04 | Yerel / Çevrimdışı Akıllı Yardımcı Araçlar (Sıfır Bulut Zorunluluğu) | — | Planlandı |
| GH-17.05 | Akıllı Sahne Doktoru ve Otomatik Onarım Önerileri (Diagnostics 2.0) | — | Planlandı |
| GH-17.06 | Doğal Dilden Başlangıç Sahnesi ve Prototip İskeleti Üretici | — | Planlandı |
| GH-17.07 | Ajanlar İçin Tek Dosyalık Bağlam Özeti (llms.txt & sdk-manifest.json) | D10.6 | Teslim var |
| GH-17.08 | Deterministik Hata Yeniden Üretim ve Ajan Otomatik Yamalama Döngüsü | — | Planlandı |

## 18 · Tür Şablonları, Örnek Oyun Kütüphanesi ve Etkileşimli Öğrenme Ekosistemi (3/8)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-18.01 | 12 Üretim Kalitesinde Tür Başlangıç Şablonu (mathot_cli.py new) | D10.3, D11.2, D17.2 | Teslim var |
| GH-18.02 | Tarayıcı İçi Canlı Kod + WebAssembly Oyun Alanı (Mathot Playground) | D11.3 | Teslim var |
| GH-18.03 | "Sıfırdan Yayına Mathot 2D Kitabı" (İngilizce Tam Sürüm) | — | Planlandı |
| GH-18.04 | Mathot 2D Tarif Defteri (*50+ Problem-Çözüm Tarifi*) | — | Planlandı |
| GH-18.05 | Vitrin Oyunları Mimari Otopsi Rehberleri | — | Planlandı |
| GH-18.06 | CC0 Başlangıç Varlık Paketi (Starter Asset Pack) | — | Planlandı |
| GH-18.07 | 1.x / Diğer 2D Motorlardan Göç Kılavuzları | — | Planlandı |
| GH-18.08 | Her Belge Kod Örneğinin CI'da Otomatik Derlenmesi (Doctest Disiplini) | D11.2, D18.8, D18.14 | Teslim var |

## 19 · Ekosistem, Paket Yöneticisi, Açık Standart Köprüleri ve Topluluk Altyapısı (1/8)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-19.01 | Tek Komutluk Taşınabilir Kurulum ve Sürüm Yöneticisi (mathotup / Paket Yöneticileri) | — | Planlandı |
| GH-19.02 | Kilit Dosyalı Hafif Eklenti ve Modül Yöneticisi (mathot_cli.py pkg) | — | Planlandı |
| GH-19.03 | Doğrudan .aseprite Canlı Bağlantısı (Zero-Export Art Workflow) | — | Planlandı |
| GH-19.04 | Tiled, LDtk, TexturePacker ve Audacity/Reaper İşaretçi Köprüleri | — | Planlandı |
| GH-19.05 | Harici Dil Bağlamaları İçin Kararlı Saf C ABI (libmathot_capi) | — | Planlandı |
| GH-19.06 | Game Jam Hızlı Başlatma ve Tek Tıkla Teslim Modu (mathot_cli.py jam) | — | Planlandı |
| GH-19.07 | Canlı Dokümantasyon ve Örnek Vitrin Barındırma Otomasyonu | D18.8 | Planlandı |
| GH-19.08 | İngilizce ürün yüzeyi ve tek belge sitesi | D18.7, D18.8, D18.9, D18.10, D18.11, D18.12, D18.13, D18.14, D18.15, D18.16 | Teslim var |

## 20 · Mathot 3.0 Ufku — 2.5D Hibrit Derinlik (HD-2D), Yüksek Frekanslı Sunum ve Ticari Ölçek (1/9)

| Kimlik | Hedef | Paket | Durum |
|---|---|---|---|
| GH-20.01 | İsteğe Bağlı 2.5D Derinlik ve Perspektif Parallax Kamerası (*HD-2D Kipi*) | — | Planlandı |
| GH-20.02 | 2.5D Yükseklik Haritalı Gölgeler ve Eğimli Düzlem Kartları (Billboard & Ground Planes) | — | Planlandı |
| GH-20.03 | HDR10 / Geniş Renk Gamı (Rec.2020 / Display P3) Sunum Boru Hattı | — | Planlandı |
| GH-20.04 | Ultra Düşük Gecikmeli Girdi-Foton (Input-to-Photon) Boru Hattı | — | Planlandı |
| GH-20.05 | Büyük Ticari Projeler İçin Çoklu Ekip ve Büyük Depo Ölçeklenebilirliği | — | Planlandı |
| GH-20.06 | Bulut Kayıt Çakışma Çözücüsü ve Kriptografik İlerleme Koruması | — | Planlandı |
| GH-20.07 | Uzun Ömürlü Geriye Uyumluluk ve Otomatik Proje Göç Aracı (mathot_cli.py migrate) | D15.7 | Teslim var |
| GH-20.08 | Tam Kapsamlı Bayrak Gemisi Oyun (*Mathot Flagship Vertical Slice*) | — | Planlandı |
| GH-20.09 | Sıfır Regresyonlu 3.0 Ticari Üretim Sertifikası | — | Planlandı |
