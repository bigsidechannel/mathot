# Mathot Yeni Dönem İleri Seviye Gelecek Hedefleri ve Uzun Vadeli Mimari Vizyon (`2.1` → `3.0+`)

Bu belge, **Mathot 2.0.0** kararlı sürümünün ardından motoru "çalışan saf C23 2D motor çekirdeği" aşamasından **"dünya çapında bağımsız ekiplerin, eğitimcilerin, teknik sanatçıların ve otonom yazılım ajanlarının birincil tercihi olan endüstri lideri 2D oyun üretim platformu"** seviyesine taşıyacak kapsamlı, uzun vadeli ve ölçülebilir mühendislik hedeflerini tanımlar.

Mevcut mimari temel için [Mimari](MIMARI.md), kısa sürüm özeti için [Ana Yol Haritası](ROADMAP.md), güncel teslim durumu için [Durum](DURUM.md) ve kalite doğrulama kuralları için [Kabul Kriterleri](KABUL_KRITERLERI.md) esas alınır.

---

[2.1 mimari kararları](kararlar/006-profesyonel-studio.md) ve [D15–D19 paketleri](DALGA_KUYRUGU.md) önceliklidir.
İlk Hub, tür şablonları ve belge örnekleri (`GH-07.01`, `GH-18.01`, `GH-18.08`) önceki kanıtlarını korur.
Bağımsız açılış, panel düzeni, oyun mantığı, örnekleme, motor dağıtımı ve ürün dili için ayrı kabul tanımları açıldı.
[Faz grafiği](atlas/studio.svg) yalnız bu programa ait paketleri sayar.

## 1. Değişmez Mimari DNA ve Mühendislik İlkeleri

Yeni dönemdeki hiçbir özellik aşağıdaki yedi çekirdek ilkeyi zayıflatamaz:

1. **%100 Saf ISO C23 Çekirdek Disiplini:** Çekirdek motor (`include/mathot/`, `src/`), çalışma zamanı (`src/game_runtime/`), görsel editör (`apps/studio/`) ve bağımsız oynatıcı (`apps/player/`) C++ derleyicisi, gizli RTTI/istisna yükü veya harici ağır GUI çerçeveleri olmadan saf C23 ile yazılır.
2. **Sıcak Döngüde Sıfır Yığın Tahsisi (Zero-Allocation Hot Loop):** Kare içi fizik, çizim hazırlığı, ses miksajı, yapay zekâ, betik yürütme ve ağ adımları önceden ayrılmış doğrusal arenalar, kuşaklı tutamaç havuzları (`pool`) ve sabit üst sınırlı tamponlar üzerinde çalışır.
3. **Tek Çalışma Zamanı Eşliği (`mathot_studio_runtime`):** Studio içinde `F5` ile başlatılan önizleme ile dışa aktarılan bağımsız `mathot-player` ikilisi aynı simülasyon kodunu paylaşır; editörde görülen davranış ile yayınlanan oyunun davranışı bit düzeyinde uyumludur.
4. **Sıfır Tüketici Sızıntısı ve Temiz ABI:** Genel SDK (`include/mathot/`) hiçbir dahili editör veya Vulkan başlığını dışarı sızdırmaz; sıcak yeniden yüklenen oyun modülleri yalnızca sürüm korumalı tek başlık [`mathot_sdk2d.h`](../assets/editor/mathot_sdk2d.h) ABI sözleşmesine bağlanır.
5. **Çapraz Mimari Determinizm:** Aynı başlangıç tohumu (`rng`) ve girdi akışı (`net_replay`), `x86_64`, `ARM64` ve `WASM32` hedeflerinde aynı sabit adımlı dünya durumunu üretir.
6. **Sanitizer, Fuzzing ve Görsel Eşlik Kapısı:** Her yeni alt sistem `ASan`, `LSan`, `UBSan`, `clang-tidy`, ayrıştırıcı fuzzing korpusu ve `soft2d` ↔ `Vulkan` referans görüntü karşılaştırmasından geçmeden kararlı dala alınmaz.
7. **İnsan + Ajan Ortak Üretim Ergonomisi:** Her görsel Studio aracı aynı zamanda başsız (headless) CLI ve şemalı otomasyon protokolü üzerinden deterministik olarak sürülebilir.

---

## 2. Sürüm Ufku ve Dalga Bağımlılık Haritası

```mermaid
flowchart LR
  V20["Mathot 2.0.0\nSaf C23 + Vulkan 2D Temeli"] --> V21["Mathot 2.1\nÜretkenlik, Project Hub,\nYerleşik Betik & Auto-Tile"]
  V21 --> V22["Mathot 2.2\nRender Graph, Yumuşak 2D Gölge,\nİskelet Animasyon & GPU VFX"]
  V22 --> V23["Mathot 2.3\nİleri Fizik Eklemleri, Yıkılabilir Dünya,\nUyarlanabilir Müzik & MSDF UI"]
  V23 --> V24["Mathot 2.4\nVeri Yönelimli SoA ECS,\nFiber İş Grafiği & Açık Dünya Akışı"]
  V24 --> V25["Mathot 2.5\nEvrensel Yayın: WebGPU, Mobil,\nSteam Deck, .pak v2 & Modlama"]
  V25 --> V30["Mathot 3.0\nDeterministik Rollback Multiplayer,\nZaman Yolculuklu Debug, MCP & HD-2D"]
```

| Sürüm Ufku | Ana Tema | Kapsanan Stratejik Alanlar | Birincil Çıktı |
|---|---|---|---|
| **2.1.x** | Studio ve motorun profesyonelleştirilmesi | Alan 01, 04, 06, 07, 13, 18, 19 | Genel oyun mantığı, doku kalitesi, tek dağıtım, İngilizce belgeler, bağımsız Project Hub, yerleşik betik sekmesi, Blob Auto-Tiling, 12 tür şablonu, Aseprite/LDtk/Tiled doğrudan köprüleri |
| **2.2.x** | Görsel sıçrama, 2D ışık/gölge ve karakter hareketi | Alan 01, 02, 12 | 2D Render Graph, SDF yumuşak gölgeler, PBR-2D normal map, HDR post-process, 2D iskelet/IK/mesh deformasyon, GPU parçacıklar |
| **2.3.x** | Derin mekanikler, etkileşimli ses ve tipografi | Alan 03, 08, 10, 11 | Tam fizik eklem çözücü, yıkılabilir 2D arazi, akışkanlar, uyarlanabilir müzik/DSP, MSDF zengin metin, erişilebilirlik ve diyalog motoru |
| **2.4.x** | Ölçeklenebilir veri yönelimli çekirdek | Alan 05, 14, 15, 16 | SoA arketip ECS, iş çalan fiber görev grafiği, sonsuz dünya yığın akışı, `.pak v2` artımlı varlık pişirici, yerleşik kare/GPU profilleyici |
| **2.5.x** | Evrensel dağıtım, mağaza ve mod ekosistemi | Alan 13, 14, 19 | Tek tıkla WASM/WebGPU, Android, iOS, macOS Universal, Steam Deck/Steamworks köprüsü ve güvenli oyuncu modlama altyapısı |
| **3.0.x+** | Ağ, zaman yolculuğu, ajan-yerel üretim ve 2.5D | Alan 09, 15, 17, 20 | GGPO tarzı deterministik rollback netcode, yetkili sunucu, kare kare geri sarılabilir hata ayıklayıcı, yerleşik MCP sunucusu ve isteğe bağlı HD-2D derinlik katmanı |

---

## 3. Stratejik Mühendislik Alanları ve İleri Seviye Hedefler

[Güncel sayı ve her hedefin paketleri](atlas/HEDEFLER.md) · [Alan çubukları](atlas/future.svg)

Aşağıdaki her hedef benzersiz bir kimlik (`GH-AA.HH`) taşır ve doğrudan uygulanabilir bir mimari paket olarak tasarlanmıştır.

---

### Alan 01 · Yeni Nesil Vulkan 2D Render Boru Hattı ve GPU Işıklandırma <!-- Vulkan ve ışıklandırma -->

**Mimari sıçrama:** Mevcut tek geçişli sprite ve push-constant ışık çizicisini (`src/renderer/vulkan/`), bildirimli bir **2D Render Graph** üzerine oturan, bindless dokulu, yumuşak gölgeli ve tam HDR son işlemeli (post-processing) modern bir GPU boru hattına yükseltmek.

- **`GH-01.01` · Bildirimli 2D Render Graph (`MtRenderGraph2D`):** Renk, ışık, oklüzyon, normal, yansıma ve UI geçişleri arasındaki Vulkan görüntü engellerini (`VkImageMemoryBarrier2`) ve geçici ek belleklerini (transient attachments) otomatik hesaplayan tahsissiz çerçeve grafiği.
- **`GH-01.02` · Bindless Sprite & Dolaylı Çizim (`vkCmdDrawIndexedIndirect`):** Descriptor kümesi değişimini ortadan kaldıran bindless doku dizisi ve GPU sıralamalı toplu çizim ile orta sınıf masaüstü GPU'da **60 FPS'te 250.000+ dinamik sprite/kare** çizim kapasitesi.
- **`GH-01.03` · SDF + Jump-Flooding (JFA) Yumuşak 2D Gölgeler:** Sahnedeki opak/yarı saydam oklüderlerden her kare GPU üzerinde 2D işaretli mesafe alanı üretip nokta, spot ve yönlü ışıklar için fiziksel yarı gölge (penumbra) ve çoklu sekme ortam karartması hesaplama.
- **`GH-01.04` · PBR-2D Normal, Pürüzlülük ve Emisyon Haritaları:** Her sprite ve karo katmanına isteğe bağlı `_n` (normal), `_orm` (oklüzyon/pürüzlülük/metalik) ve `_e` (kendinden ışıma) doku kanalları bağlayarak piksel sanatında ve el çizimi 2D görsellerde dinamik yüzey hacmi oluşturma.
- **`GH-01.05` · HDR16F Çizim ve Sinematik 2D Post-Processing Zinciri:** Dual-Kawase çok ölçekli Bloom, AgX/ACES 2D ton eşleme, 3D/2D HALD LUT renk derecelendirme, vinyet, kromatik sapma, film greni ve piksel-kusursuz CRT alt-piksel maskesi.
- **`GH-01.06` · 2D Kırılma, Su Yansıması ve Bozulma Katmanı (Refraction & Distortion):** Şok dalgası, sıcaklık serabı, cam kırılması ve dalgalı 2D su yüzeyi düzlem yansımasını ayrı bir hız/yer değiştirme tamponu üzerinden tek geçişte çözme.
- **`GH-01.07` · Canlı SPIR-V Özel Kullanıcı Materyalleri (`MtMaterial2D`):** Kullanıcının yazdığı `.frag` / `.vert` gölgelendiricilerini arka planda derleyip SPIR-V yansımasıyla (`uniform` / `push_constant` alanlarını otomatik çıkararak) Studio Inspector'da anında sürgü ve renk seçiciye dönüştürme; derleme hatasında önceki çalışan pipeline'ı koruma.
- **`GH-01.08` · Dinamik GPU Mega-Atlas ve Sıkıştırılmış Doku Akışı:** Çalışma zamanında skyline/shelf algoritmasıyla kendini birleştiren (defragmenting) LRU doku sayfaları; masaüstünde `BC7`, mobil ve web hedeflerinde `ASTC` / `ETC2` donanım sıkıştırmalı doku yükleme.
- **`GH-01.09` · Alt-Piksel Titremesiz (Jitter-Free) Çoklu Çözünürlük ve VRR Sunumu:** Tamsayı ölçekli piksel sanatı kipi ile pürüzsüz alt-piksel HD vektör kamera kipini aynı sahnede karıştırabilme; `60/120/144/240 Hz` değişken yenileme hızı (FreeSync/G-Sync) düşük gecikmeli swapchain zamanlaması.
- **`GH-01.10` · Doku bazında ölçekleme ve mip zinciri:** Smooth 2D ve Pixel Art aynı sahnede çalışır. %58 dahil kesirli yakınlaştırmada karolar ve sprite atlasları sızıntı, titreme ve bellek maliyeti açısından karşılaştırılır.

---

### Alan 02 · İleri 2D İskelet, Deformasyon ve Prosedürel Animasyon <!-- İskelet ve animasyon -->

**Mimari sıçrama:** Kare tabanlı (`src/animation/`) sprite geçişlerinin yanına kemik hiyerarşisi, ağırlıklı 2D ağ bükme, ters kinematik ve fizik destekli ikincil hareket eklemek.

- **`GH-02.01` · Hiyerarşik 2D İskelet Çekirdeği (`MtSkeleton2D`):** Sabit bellek bütçeli kemik ağaçları, yerel/dünya dönüşüm matrisi önbelleği, kemik yuvaları (silah/şapka/efekt bağlama noktaları) ve SIMD hızlandırmalı toplu poz değerlendirme.
- **`GH-02.02` · Ağırlıklı 2D Üçgen Ağ Deformasyonu (2D Skinned Mesh):** Tek bir PNG parçasını Delaunay üçgenlemesiyle ağa dönüştürüp her köşeye en fazla 4 kemik ağırlığı atayarak nefes alma, pelerin dalgalanması ve organik bükülme sağlama.
- **`GH-02.03` · 2D Ters Kinematik (Two-Bone & FABRIK IK) Çözücüsü:** Karakter ayaklarının eğimli araziye ve basamaklara otomatik basması, kolların ve bakış yönünün fare/hedef konumuna açı kısıtlarıyla doğal yönelmesi.
- **`GH-02.04` · Çok Katmanlı Animasyon Durum Makinesi ve 1D/2D Blend Space:** Alt gövde koşarken üst gövdenin saldırı/nişan animasyonu oynatabilmesi (kemik maskeleme), hız ve açı eksenlerinde kesintisiz üçgensel hareket harmanlaması ve katkısal (additive) geri tepme/hasar sarsıntısı.
- **`GH-02.05` · Studio Görsel Dope Sheet ve Bezier Eğri Düzenleyicisi:** Anahtar kareleri çoklu seçip kaydırma/ölçekleme, kübik Bezier hız eğrileri, kare-hassas olay izleri (hitbox aç/kapat, ayak sesi, parçacık patlaması) ve onion-skinning görünümü.
- **`GH-02.06` · Prosedürel İkincil Hareket (Verlet Yay Zincirleri):** Saç, kuyruk, anten, pelerin ve asılı aksesuarların ana kemik ivmesine göre ekstra animatör emeği gerektirmeden doğal salınım yapması.
- **`GH-02.07` · Hacim Koruyucu Squash & Stretch ve Darbe İfadesi:** Zıplama, yere iniş ve çarpışma anlarında alanı (`sx * sy ≈ 1`) koruyan prosedürel esneme, hit-stop (kare dondurma) ve beyaz flaş ilkelleri.
- **`GH-02.08` · Açık İskelet ve Piksel Sanatı İçe Aktarıcıları:** Spine JSON/ikili, DragonBones ve Aseprite (`.aseprite` katman + frame tag + slice) dosyalarını harici dönüştürücü gerektirmeden doğrudan yerel Mathot animasyon varlığına çevirme.
- **`GH-02.09` · Kalabalık Sahne Animasyon LOD ve GPU Örnekleme (Instanced Pose):** Ekran dışındaki veya uzaktaki yüzlerce düşmanın poz güncelleme sıklığını düşürme ve pişirilmiş (baked) poz dokusuyla binlerce animasyonlu karakteri tek çizim çağrısında çizme.

---

### Alan 03 · Yüksek Hassasiyetli 2D Fizik, Eklemler, Akışkan ve Yıkılabilir Dünya <!-- Fizik ve yıkılabilir dünya -->

**Mimari sıçrama:** `src/physics/physics2.c` içindeki temel katı cisim, CCD ve yay çözücüsünü tam kısıtlı mekanik sistemleri, özel platformer karakter fiziğini, yıkılabilir araziyi ve çapraz platform bit-determinizmini kapsayacak şekilde genişletmek.

- **`GH-03.01` · Tam Kısıt ve Eklem Çözücüsü (Sequential Impulse + Warm Starting):** Motorlu ve açı limitli döner menteşe (`revolute`), prizmatik ray (`prismatic`), makara (`pulley`), dişli (`gear`), kaynak (`weld`) ve araç süspansiyon (`wheel`) eklemleri.
- **`GH-03.02` · XPBD / Verlet Halat, Zincir ve Kanca (Grappling Hook) Sistemi:** Engellerin etrafına gerçekçi dolanabilen, kopma gerilimi tanımlanabilen ve oyuncu ağırlığını taşıyan çok segmentli halat/kablo fiziği.
- **`GH-03.03` · Üretim Sınıfı 2D Karakter Kontrolcüsü (`MtCharacterController2D`):** Eğimli yüzey tırmanma ve kayma eşik açısı, otomatik basamak çıkma (`step_offset`), hareketli/dönen platform hız mirası, tavan köşe yumuşatma (`corner_correction`), duvar tutunma/kayma ve tek yönlü platform içinden geçme.
- **`GH-03.04` · Çapraz Mimari Bit-Deterministik Fizik Kipi (`MT_PHYSICS2_DETERMINISTIC`):** FMA kapatılmış IEEE-754 sıkı yazılım sarmalayıcısı veya `Q32.32` sabit nokta aritmetiği ile `x86_64`, `ARM64` ve `WASM32` üzerinde 1.000.000 kare boyunca sıfır sapmalı simülasyon (rollback çok oyunculu temel taşı).
- **`GH-03.05` · Gerçek Zamanlı Poligon Kesme ve Yıkılabilir 2D Dünya:** Boolean poligon farkı/kesişimi ve Voronoi kırılma şablonlarıyla mermi, patlama veya lazer darbesinde dinamik olarak parçalanan, kütle merkezi ve çarpışma ağları anında yeniden hesaplanan nesneler.
- **`GH-03.06` · 2D Yumuşak Cisim (Soft-Body) ve Basınçlı Jöle Fiziği:** Hacim koruyucu basınçlı kapalı poligon ağları ile ezilip eski şekline dönen elastik yaratıklar ve deforme olabilen çevre engelleri.
- **`GH-03.07` · 2D Sıvı, Su Yüzeyi Dalgaları ve Kaldırma Kuvveti (Buoyancy):** 1B sığ su dalga denklemli etkileşimli su yüzeyleri, Arşimet batma/yüzme hacim hesabı ve yerel SPH (Smoothed Particle Hydrodynamics) sıçrama/lav/asit akışkan bölgeleri.
- **`GH-03.08` · Dönen Konveks/Konkav Çokgenler İçin İkili TOI Swept CCD:** Yüksek hızlı dönen bıçaklar ve mermiler arasında tünellemeyi (tunneling) sıfırlayan muhafazakâr ilerlemeli (conservative advancement) temas zamanı çözücüsü; konkav şekiller için otomatik Bayazit konveks ayrıştırma.
- **`GH-03.09` · Dinamik BVH + Uzamsal Hash Hibrit Broad-Phase ve Uyku Adaları:** Hem 1 piksel mermilerin hem de dev bölüm sonu canavarlarının aynı sahnede bulunduğu çok ölçekli dünyalarda `O(N)` yakınsak çakışma elemesi, temas kalıcılığı ve hareketsiz cisim adalarını uyutma (`island sleeping`).

---

### Alan 04 · Büyük Ölçekli Dünya, Otomatik Döşeme (Auto-Tiling) ve Prosedürel Üretim <!-- Harita ve dünya üretimi -->

**Mimari sıçrama:** `src/tilemap/` modülünü elle tek tek karo boyanan basit bir ızgaradan, kural tabanlı otomatik arazi sentezleyen ve kesintisiz açık dünyaları arka planda akıtan bir dünya motoruna dönüştürmek.

- **`GH-04.01` · 16/47-Bit Blob Auto-Tiling ve Wang Karo Kural Motoru:** Komşu bit maskelerine göre iç/dış köşeleri, kenarları ve T-kavşaklarını boyama anında otomatik seçen, ağırlıklı rastgele varyant ve animasyonlu karo destekleyen kural tabloları.
- **`GH-04.02` · İzometrik, Elmas, Altıgen (Hexagonal) ve Kademeli Izgara Desteği:** Dikdörtgen ızgaranın yanında strateji, taktik RPG ve şehir kurma oyunları için tam koordinat dönüşümlü (`world <-> cell`), Y-sıralamalı (Y-sort) ve yükseklik ofsetli ızgara türleri.
- **`GH-04.03` · Karodan Otomatik Birleşik Çarpışma Poligonu Üretimi:** Binlerce ayrı karo AABB'si yerine bitişik dolu karoları açgözlü dikdörtgen birleştirme (greedy meshing) ve Marching Squares eğimli kontur çıkarma ile minimum sayıda kenar zincirine indirgeme (iç kenar takılmasını — *ghost vertex* — tamamen yok etme).
- **`GH-04.04` · Sonsuz / Açık Dünya Yığın Akışı (`MtWorldStreamer2D`):** Dünyayı `64x64` karoluk yığınlara bölüp oyuncu kamerası ilerledikçe arka plan iş kuyruğunda (`jobs`) kare düşürmeden yükleyen/boşaltan ve `>100.000` birimlik koordinatlarda yüzer orijin (`floating-origin`) ile kayan nokta titremesini önleyen akış yöneticisi.
- **`GH-04.05` · 2D Spline Arazi Şeritleri (Ferr2D / SpriteShape Tarzı):** Bezier/Catmull-Rom eğrileri boyunca üst çim kabuğu, iç toprak dolgusu ve otomatik çarpışma yüzeyi üreten serbest biçimli organik tepe, mağara ve boru aracı.
- **`GH-04.06` · Çok Katmanlı Derinlik, Parallax ve Kamera Bölge Tetikleyicileri:** Sonsuz tekrarlanan yatay/dikey parallax arka planlar, ön plan silüet katmanları ve odaya girildiğinde yumuşak geçişle kilitlenen Metroidvania kamera sınır bölgeleri.
- **`GH-04.07` · Yerleşik Prosedürel Dünya Üretim Kütüphanesi (`MtProcGen2D`):** Deterministik PCG32 tohumlu Wave Function Collapse (WFC) karo çözücüsü, BSP / hücresel otomat mağara-zindan üreticisi, Delaunay + MST oda bağlayıcı ve Poisson-disk doğal bitki/kaya dağıtıcısı.
- **`GH-04.08` · LDtk (`.ldtk`) ve Tiled (`.tmj` / `.tsx`) Doğrudan İçe Aktarıcı ve Canlı İzleyici:** Harici harita editörlerinde kaydedilen katmanları, özel varlık alanlarını (entity properties) ve çarpışma gruplarını dosya değiştiği anda Studio sahnesine kayıpsız yansıtma.
- **`GH-04.09` · Harita Üstü Veri Katmanları (IntGrid / Isı Haritaları):** Görsel karolardan bağımsız olarak yapay zekâ tehlike maliyeti, biyom kimliği, rüzgâr/akıntı yönü ve ayak sesi yüzey malzemesi (taş, çim, metal, su) tutan hızlı bit-paketlenmiş veri katmanları.

---

### Alan 05 · Veri Yönelimli ECS Çekirdeği, Bellek Mimarisi ve Çok İş Parçacıklı İş Çizelgeleyici <!-- ECS, bellek ve iş çizelgeleme -->

**Mimari sıçrama:** Kurşun cehennemi (bullet-hell), koloni simülasyonu ve sürü oyunlarında yüz binlerce aktif nesneyi önbellek ıskalaması (cache miss) olmadan tüm CPU çekirdeklerinde paralel koşturmak.

- **`GH-05.01` · Saf C23 Arketip + SoA (Structure-of-Arrays) ECS (`MtWorldECS`):** 64-bayt önbellek satırı hizalı bileşen sütunları, kuşaklı 64-bit varlık kimlikleri (`32-bit indis + 16-bit kuşak + 16-bit bayrak`) ve C23 `_Generic` / makro tabanlı tip güvenli bileşen erişimi.
- **`GH-05.02` · Sıfır Tahsisli Sorgu Motoru ve Değişim İzleme:** `ALL`, `ANY`, `NONE` ve kirli sayfa bit maskeli `CHANGED` filtreleriyle yalnızca değişen bileşen yığınlarını tarayan yüksek verimli sorgu yineleyicileri; **100.000 aktif varlık hareket+çarpışma ön elemesi < 1,5 ms**.
- **`GH-05.03` · Ertelenmiş Komut Tamponları (`MtEcsCommandBuffer`):** Paralel çalışan iş parçacıklarının kilit (mutex) kullanmadan varlık oluşturup silebilmesi ve kare bariyerinde deterministik sırayla dünya arketiplerine uygulanması.
- **`GH-05.04` · Sahne Ağacı (`MtEditorNode`) ↔ `MtWorldECS` Çift Yönlü Köprüsü:** Studio'nun insan dostu hiyerarşik düğüm ağacı ile yüksek hızlı SoA ECS çalışma zamanı arasında kayıpsız derleme ve canlı Inspector yansıtması.
- **`GH-05.05` · Derin İç İçe Prefab ve Varyant Miras Sistemi:** Bir prefab içinde başka prefab'lar barındırabilme, alan düzeyinde üzerine yazma (`property override`) maskesi, kaynak prefab güncellendiğinde tüm sahnelerdeki örneklerin üzerine yazılmamış alanlarını atomik güncelleme.
- **`GH-05.06` · İş Çalan (Work-Stealing) DAG Görev Grafiği (`MtJobGraph`):** Sistemlerin okuduğu/yazdığı bileşen kümelerinden otomatik bağımlılık grafiği çıkarıp fizik, animasyon, parçacık, AI ve çizim sıralamasını tüm çekirdeklere dağıtan kilit-serbest (lock-free Chase-Lev deque) çizelgeleyici.
- **`GH-05.07` · Sistem Veri Yarışı (Data-Race) Doğrulayıcısı:** Debug ve ASan/TSan kiplerinde aynı bileşen sütununa eşzamanlı yazma veya okuma+yazma çakışmasını çalışma anında yakalayıp kesin sistem adlarıyla raporlayan güvenlik katmanı.
- **`GH-05.08` · Çapraz Platform SIMD Soyutlaması (`MtSimd4f`):** `SSE4.2/AVX2` (x86_64), `NEON` (ARM64) ve `wasm_simd128` (WebAssembly) üzerinde tek C23 arayüzüyle 4'lü/8'li vektörize dönüşüm, AABB kesişimi, parçacık entegrasyonu ve ses DSP karıştırması (saf skaler C23 yedekli).
- **`GH-05.09` · Hiyerarşik Bellek Bütçesi Kotaları ve Parçalanma Denetçisi:** Her alt sisteme (`renderer`, `physics`, `audio`, `script`, `ui`, `ecs`) açık üst bellek kotası atama, kare sonu `frame_arena` sıfırlama doğrulaması ve 72 saatlik sürekli çalışmada sıfır yığın parçalanması garantisi.

---

### Alan 06 · Mathot Script 2.0, Yerleşik Kod/Betik Düzenleyici ve C23 Hot-Reload Ekosistemi <!-- Script 2.0 ve C23 araçları -->

**Mimari sıçrama:** Hem harici IDE'de saf C23 yazan sistem programcılarına hem de Studio içinden çıkmadan hızlı oyun mantığı/ara sahne kodlamak isteyen tasarımcılara birinci sınıf, hatasız ve yüksek hızlı bir programlama deneyimi sunmak.

- **`GH-06.01` · Kayıt Tabanlı (Register-Based) Sıkı Tipli `script_vm` 2.0:** Yığın tabanlı VM'den kayıt tabanlı 32-bit sabit genişlikli komut kümesine geçiş; isteğe bağlı statik tip çıkarımı, `struct`/`enum`/sabit kapasiteli dizi türleri ve 3-5 kat daha hızlı baytkod yürütme.
- **`GH-06.02` · Birinci Sınıf Korutinler, Zamanlayıcılar ve Sinyal Bekleme:** Ara sahne, boss saldırı kalıpları ve diyalog akışlarını durum makinesi karmaşası olmadan doğrusal yazmayı sağlayan `yield`, `wait_frames(n)`, `wait_seconds(t)` ve `await_event("door_opened")` ilkelleri (tamamı kaydedilebilir ve rollback uyumlu!).
- **`GH-06.03` · Studio İçi Yerleşik Hafif Betik Düzenleyici Sekmesi:** Saf C23 + Vulkan ile çizilen, Piece-Table metin tamponlu, UTF-8 tam uyumlu, sözdizimi renklendirmeli, satır numaralı, çoklu geri almalı, arama-değiştirmeli ve `<5 ms` artımlı arka plan derlemeli yerleşik kod paneli.
- **`GH-06.04` · Tıklanabilir Tanılama ve Canlı Betik Hata Ayıklayıcı (Debugger):** Derleme veya çalışma zamanı hatasında Studio Console'dan tek tıkla ilgili dosya/satır/sütuna odaklanma; kesme noktası (breakpoint), adım adım yürütme (`F10`/`F11`), çağrı yığını ve canlı yerel değişken inceleme.
- **`GH-06.05` · Language Server Protocol (`mathot_cli.py lsp`) Sunucusu:** VS Code, Neovim, Zed ve Helix gibi harici kod editörlerinde Mathot Script ve `.mtscene`/`.input` sembolleri için otomatik tamamlama, tanıma gitme ve anlık hata altı çizme desteği.
- **`GH-06.06` · `mtscript -> C23` AOT (Ahead-of-Time) Derleyici:** Yayın derlemelerinde (`Release`, `WASM`, mobil/konsol) tüm doğrulanmış Mathot Script dosyalarını okunabilir saf C23 kaynak koduna çevirip ana ikiliye statik bağlayarak yorumlayıcı ek yükünü sıfırlama.
- **`GH-06.07` · `mathot_sdk2d.h` ABI v2 ve Şema Göçlü C23 Hot-Reload:** C23 `MT_EXPORT_FIELD` yansıma makrolarıyla oyun `struct` alanlarını Studio Inspector'da otomatik düzenlenebilir kılma; geliştirici `GameState` yapısına yeni alan eklediğinde bile mevcut çalışma zamanı durumunu isim/tip eşleşmesiyle çökmeden yeni DLL/SO'ya aktarma.
- **`GH-06.08` · Kodsuz Rules (`mathot-rules-v2`) ↔ Betik Köprüsü:** Mevcut görsel Olay-Eylem kurallarından özel betik fonksiyonlarını parametrelerle çağırabilme ve karmaşıklaşan bir görsel kural listesini tek tıkla okunabilir Mathot Script koduna dönüştürebilme.
- **`GH-06.09` · Güvenli Kum Havuzu (Deterministic Sandbox) Kotaları:** Betik başına maksimum CPU talimat bütçesi, maksimum yığın/çağrı derinliği ve dosya/ağ erişim yasağı ile hem sonsuz döngülerin editörü dondurmasını önleme hem de güvenli oyuncu modlamasını mümkün kılma.
- **`GH-06.10` · Oyundan bağımsız değişken, olay ve kural modeli:** Başlangıçta puan ve oyun davranışı yoktur. Kurallar, Script, C23, HUD, kayıt ve tekrar aynı tür denetimli veriyi kullanır. Eski projeler açılırken değişmez.
- **`GH-06.11` · Public C23 SDK pencere, girdi ve eylem ergonomisi:** `window.h` fare, metin ve gamepad olaylarını `MtEvent` içinde verir. `MtWindowConfig` tam ekran, dikey eşzamanlama, HiDPI, en küçük boyut ve simgeyi destekler. `input.h` okunabilir `MtKey` sıralamasıyla eylem bağlar. Eski tüketiciler değişmeden derlenir.

---

### Alan 07 · Mathot Studio 3.0 — Profesyonel Üretim Ortamı ve Kullanıcı Deneyimi <!-- Studio ve kullanıcı deneyimi -->

**Mimari sıçrama:** Obsidian Dark tasarım sistemini (`docs/UI_TASARIM_SISTEMI.md`) tam teşekküllü, klavye öncelikli, çok monitörlü, eklenti destekli ve ekip çalışmasına uygun bir 2D oyun üretim stüdyosuna evriltmek.

- **`GH-07.01` · Project Hub (Karşılama ve Şablon Merkezi):** `mathot-editor` argümansız açıldığında son projeleri küçük sahne önizlemeleriyle listeleyen, tek tıkla tür şablonlarından yeni proje oluşturan, harici vitrin oyunlarına yönlendiren ve eksik SDK/sürüm uyarılarını gösteren başlangıç ekranı.
- **`GH-07.02` · Yerleştirilebilir (Docking) Çalışma Alanları ve Çoklu Monitör:** Panelleri sürükleyip bölme/sekmeleştirme, ikinci monitöre ayrı işletim sistemi penceresi olarak ayırma ve tek tuşla *Scene*, *Tilemap*, *Animation*, *Scripting*, *Audio*, *Profile* çalışma alanı düzenleri arasında geçiş.
- **`GH-07.03` · `Ctrl+K` Evrensel Komut Paleti ve Bulanık Arama (Fuzzy Finder):** Sahne düğümleri, varlık dosyaları, editör komutları, ayarlar ve kılavuz başlıkları arasında milisaniyede bulanık arama yapıp klavyeden el kaldırmadan her eylemi çalıştırma.
- **`GH-07.04` · Yerleşik Sprite, 9-Slice, Pivot ve Hitbox Atölyesi:** Harici araca çıkmadan sprite pivot noktasını, UI 9-slice kenar boşluklarını, animasyon kare dilimlerini ve kareye özel saldırı/hasar kutularını (`hitbox` / `hurtbox`) doğrudan görsel tuval üzerinde çizme.
- **`GH-07.05` · Görsel Ara Sahne ve Zaman Çizelgesi Kurgulayıcısı (Cutscene Sequencer):** Kamera hareketi, oyuncu kilidi, diyalog satırları, müzik geçişleri, ışık değişimleri ve karakter animasyonlarını tek bir çok izli zaman çizelgesinde sarıp önizleme.
- **`GH-07.06` · Akıllı Cetveller, Hizalama Rehberleri ve Çoklu Sahne Dünya Görünümü:** Nesne sürüklerken komşu nesne kenarlarına/merkezlerine otomatik yapışan dinamik akıllı rehber çizgileri (Figma tarzı mesafe ölçümü) ve Metroidvania odalarını tek dev dünya haritasında yan yana görüp düzenleme (*World Grid Overview*).
- **`GH-07.07` · C23 Studio Eklenti (Plugin) Mimarisi (`MtStudioPluginApi`):** Ekiplerin oyuna özel diyalog tablosu, düşman dalga düzenleyicisi veya özel gizmo panellerini saf C23 paylaşımlı modülü olarak Studio'ya güvenli ABI üzerinden bağlayabilmesi.
- **`GH-07.08` · Git Dostu Sahne Birleştirme (`scene-diff` / `scene-merge`) ve WAL Çökme Kurtarma:** İki geliştiricinin aynı sahnede farklı düğümleri düzenlediğinde çakışmasız otomatik üç yönlü birleştirme yapan CLI aracı ve elektrik kesintisinde bile son işlemi koruyan yazma öncesi günlük (Write-Ahead Log).
- **`GH-07.09` · Etkileşimli Editör İçi Öğretici Turlar (Interactive Tours):** İlk kez açan kullanıcıya ilgili düğmeyi vurgulayarak 5 dakikada sahne kurma, kural ekleme, `F5` ile oynama ve paketlemeyi öğreten yerleşik rehber kipi.
- **`GH-07.10` · Sahne yüklemeden çalışan Hub ve boş şablon:** Project Hub gizli bir oyun başlatmaz. Empty 2D sıfır nesneyle, Minimal Technical Showcase yalnız seçimle açılır. Hub ve CLI aynı katalogdan üretir.
- **`GH-07.11` · Studio panel düzeni ve kural düzenleme:** Ortak ölçüler, bileşen Inspector, ayrı Rules sekmesi ve değişken bağlama akışı %100–200 ölçeklerde klavye ve fareyle kullanılabilir.

---

### Alan 08 · Etkileşimli Ses Motoru, Müzik Durum Sistemi ve Saf C23 DSP <!-- Ses ve müzik -->

**Mimari sıçrama:** Harici ticari ses ara katmanlarına (middleware) bağımlılık duymadan, doğrudan saf C23 `audio` + `audio_dsp` içinde profesyonel olay tabanlı ses ve uyarlanabilir müzik motoru sunmak.

- **`GH-08.01` · Olay Tabanlı Ses Konteynerleri (Random / Sequence / Switch / Blend):** Tek bir `"footstep"` olayı tetiklendiğinde zemin malzemesine (`taş`, `çim`, `su`) göre alt küme seçen, tekrarı önleyen (no-repeat shuffle) ve perde/ses şiddeti mikro-varyasyonu uygulayan ses bankası.
- **`GH-08.02` · Ölçü ve Vuruş Kilitli Uyarlanabilir Müzik (Interactive Music Engine):** BPM, zaman işareti (`4/4`, `3/4`, `7/8`) ve ölçü/vuruş noktalarına kilitli pürüzsüz yatay bölüm geçişleri, savaş şiddetine göre dikey stem katmanlama ve senkronize zafer/tehlike stinger'ları.
- **`GH-08.03` · Saf C23 Gerçek Zamanlı DSP Efekt Zinciri:** Her ses veri yoluna (`Master`, `Music`, `SFX`, `Voice`, `UI`, `Ambience`) takılabilen 4-bant parametrik EQ, oda/mağara algoritmik reverb, kompresör/limiter, gecikme (delay), koro ve retro bitcrusher.
- **`GH-08.04` · Otomatik Sidechain Ducking ve Akıllı Ses Önceliklendirme:** Diyalog veya kritik oyun uyarısı başladığında müzik ve ortam gürültüsünü belirlenen saldırı/bırakma (attack/release) zarfıyla yumuşakça kısma; eşzamanlı ses sınırında en düşük algısal öneme sahip sesi tıklamasız (click-free fade) çalma (*virtual voice stealing*).
- **`GH-08.05` · 2D Geometri Tabanlı Ses Oklüzyonu, Yayılım ve Doppler:** Ses kaynağı ile dinleyici arasındaki katı duvar karolarını raycast/portal grafiğiyle örnekleyerek duvar arkasındaki seslere gerçekçi alçak geçiren (low-pass) boğuklaştırma ve hız tabanlı Doppler perde kayması uygulama.
- **`GH-08.06` · Studio Canlı Ses Mikseri, Spektrum ve LUFS Ölçer:** Editör içinde gerçek zamanlı FFT frekans spektrumu, tepe (dBTP) ve entegre ses yüksekliği (LUFS) göstergeleriyle kulak yormayan dengeli miksaj yapabilme ve canlı miks anlık görüntüleri (`Mix Snapshots`) kaydetme.
- **`GH-08.07` · Düşük Bellekli Akış Çözücüleri (Opus / Ogg Vorbis / QOA):** Uzun müzik ve seslendirme dosyalarını tamamını RAM'e açmadan sabit boyutlu halka tamponlardan sıfır çalışma zamanı `malloc` ile çözme; hızlı SFX için ultra düşük CPU maliyetli **QOA (Quite OK Audio)** yerel biçim desteği.
- **`GH-08.08` · Prosedürel Ses Efekti Sentezleyici (`MtSynthSfx`):** Editör içinde dalga formu, zarf (ADSR), frekans süpürme ve gürültü sürgüleriyle (sfxr/bfxr tarzı) anında zıplama, lazer, patlama, altın toplama ve UI tıklama sesi üretip `.wav`/`.qoa` olarak kaydetme.
- **`GH-08.09` · Rollback ve Geri Sarma Uyumlu Deterministik Ses Durumu:** Ağ geri sarması (rollback) veya zaman yolculuklu hata ayıklama sırasında aynı sesin çift patlamasını (flanging) önleyen olay kimliği tekilleştirme ve yumuşak zarf uzlaştırması.

---

### Alan 09 · Deterministik Rollback Netcode ve Çok Oyunculu (Multiplayer) Altyapı <!-- Çok oyunculu oyun ve ağ -->

**Mimari sıçrama:** Mevcut deterministik `net_replay` temelini, dövüş, aksiyon platformer, twin-stick arena ve co-op oyunlar için sıfır gecikme hissi veren üretime hazır bir çok oyunculu ağ katmanına dönüştürmek.

- **`GH-09.01` · GGPO Sınıfı Deterministik Rollback Oturumu (`MtRollbackSession`):** 2–8 oyuncu arasında sabit boyutlu dünya durumu halka tamponu, yerel girdi gecikmesi ayarlayıcısı, uzak girdi tahmini ve yanlış tahminde tek kare içinde `<1 ms` geri sarıp yeniden simüle etme döngüsü.
- **`GH-09.02` · Grafiksiz Yetkili Sunucu (Headless Dedicated Server):** Vulkan ve SDL penceresi olmadan yalnızca çekirdek simülasyonu koşturan, oturum başına `<5 MB` bellek tüketen, tek statik Linux/Windows C23 ikilisi olarak derlenen yetkili sunucu hedefi (`mathot-server`).
- **`GH-09.03` · İstemci Tahmini, Sunucu Uzlaştırması ve Varlık Ara Değerlemesi:** Rollback'e uygun olmayan büyük oyuncu sayılı (32–64 oyunculu 2D arena) senaryolar için anlık durum delta sıkıştırması, gecikme telafili (lag-compensated) sunucu raycast'i ve pürüzsüz konum ara değerlemesi.
- **`GH-09.04` · Özel Oyun UDP + WebRTC/WebSocket Çapraz Taşıyıcısı (`MtNetTransport`):** Paket birleştirme, güvenilir-sıralı / güvensiz-sırasız kanallar, MTU keşfi, ChaCha20-Poly1305 paket kimlik doğrulaması ve tarayıcıdaki WebAssembly oyuncusuyla masaüstü oyuncusunun aynı odada oynayabilmesi (Cross-Play).
- **`GH-09.05` · Otomatik Desync Dedektörü ve İkili Durum Farkı (State Diff) Tanılayıcısı:** Her N karede oyuncu eşleri arasında yuvarlanan `XXH64` dünya özeti alışverişi; tek bir bayt bile saptığında hangi alt sistemin veya hangi varlık alanının ayrıştığını tam alan adıyla raporlayan tanı aracı.
- **`GH-09.06` · NAT Delme, Röle, Lobi ve Oda Kodu Altyapısı:** IP adresi paylaşmadan 6 haneli oda koduyla eşleşme sağlayan hafif açık kaynak eşleştirme/röle sunucusu referans uygulaması.
- **`GH-09.07` · Yerel + Çevrimiçi Hibrit Couch Co-op Oturum Yöneticisi:** Aynı ekrandaki 2-4 yerel kumandalı oyuncunun uzaktaki başka oyuncularla tek oturumda birleşebilmesi, dinamik bölünmüş ekran / Voronoi dinamik kamera bölünmesi.
- **`GH-09.08` · Studio İçi Ağ Koşulları Simülatörü ve Çoklu Örnek (Multi-Instance) Başlatıcı:** Tek tıkla 2–4 oyuncu penceresini yan yana açıp `%5-%20 paket kaybı`, `150 ms ping` ve `40 ms jitter` altında rollback kararlılığını canlı grafiklerle sınama.
- **`GH-09.09` · İzleyici Kipi (Spectator Stream) ve Doğrulanabilir Liderlik Tekrarları:** Sadece başlangıç tohumu + sıkıştırılmış girdi akışıyla (dakikası birkaç kilobayt) canlı maç izleme ve sunucu tarafında hile doğrulamalı yüksek skor tekrar oynatımı.

---

### Alan 10 · Oyun Yapay Zekâsı, Kalabalık Yönlendirme, Anlatı ve Diyalog Sistemleri <!-- Yapay zekâ ve anlatı -->

**Mimari sıçrama:** Mevcut A* (`ai_physics2`), davranış ağacı (`behavior`) ve `steering` modüllerini karmaşık platformer hareketlerini, binlerce birimli sürüleri ve zengin dallanan hikâyeleri çözebilen bütünleşik bir oyun zekâsı katmanına taşımak.

- **`GH-10.01` · Hiyerarşik A* (HPA*) ve Jump Point Search (JPS) Hızlandırıcısı:** `1024x1024` ve üzeri büyük 2D haritalarda standart A*'a göre 10-30 kat daha hızlı, ajan yarıçapı (clearance) ve arazi hareket maliyeti duyarlı yol bulma.
- **`GH-10.02` · 2D Platformer Yerçekimli Navigasyon Grafiği (`MtPlatformNav2D`):** Yalnızca üstten görünümlü ızgarada değil, yandan görünümlü platform oyunlarında düşmanların maksimum zıplama yüksekliği/mesafesi, düşme kenarları, merdivenler ve hareketli platformlar üzerinden zıplayarak hedefe yol bulması.
- **`GH-10.03` · Akış Alanları (Flow Fields) ve ORCA Çarpışmasız Kalabalık Hareketi:** Tek bir hedefe akan 2.000+ birimin tek vektör alanıyla yönlendirilmesi ve karşılıklı hız engeli (Reciprocal Velocity Obstacles) ile birbirlerinin içinden geçmeden veya darboğazda kilitlenmeden akması.
- **`GH-10.04` · Utility AI (Puanlayıcı Karar Motoru) ve GOAP Planlayıcı:** Davranış ağaçlarına ek olarak çok değişkenli yanıt eğrileriyle en mantıklı taktik kararı seçen Utility AI ve dünya ön koşul/etki çiftlerinden dinamik eylem dizisi üreten GOAP çözücüsü.
- **`GH-10.05` · 2D Görüş Konisi, Ses Yayılımı ve Taktik Etki Haritaları (`MtPerception2D`):** Oklüzyon duyarlı görüş açısı/mesafesi, şüphelilik sayacı, son bilinen oyuncu konumu hafızası ve siper alma / kuşatma noktalarını puanlayan taktik etki haritası (influence map).
- **`GH-10.06` · Dallanan Diyalog, Anlatı ve Görev Grafiği (`MtDialogueGraph`):** Koşullu diyalog dalları, konuşmacı portre/duygu durumu tetikleyicileri, görev aşaması takibi ve kalıcı dünya bilgi tahtası (`MtBlackboard`) ile kayıt sistemine tam entegre hikâye motoru.
- **`GH-10.07` · Studio Görsel AI & Diyalog İzleyici (Live Brain Inspector):** Oyun çalışırken seçili NPC'nin aktif davranış ağacı dalını, görüş konisini, hesaplanan yolunu, Utility puanlarını ve diyalog değişkenlerini sahne üzerinde canlı katman olarak görme.
- **`GH-10.08` · Düşman Dalga, Spawn ve Tempo Yönetmeni (`MtEncounterDirector`):** Oyuncunun anlık sağlık, cephane ve performansına göre düşman dalga temposunu ve ödül dağılımını ayarlayan deterministik karşılaşma yönetmeni.
- **`GH-10.09` · Geri Sarılabilir ve Kaydedilebilir AI Durumu:** Tüm AI karar, algı ve yol bulma durumlarının yığın işaretçisi yerine düz indeksli yapılarda tutularak hem kayıt/yükleme hem de ağ rollback ile %100 uyumlu çalışması.

---

### Alan 11 · Oyun İçi UI Çerçevesi, Vektör/MSDF Tipografi, Erişilebilirlik ve Uluslararasılaştırma <!-- Arayüz ve erişilebilirlik -->

**Mimari sıçrama:** Oyun geliştiricilerin karmaşık HUD, envanter, yetenek ağacı, ayarlar menüsü ve çok dilli zengin diyalog pencerelerini her ekran oranında keskin ve erişilebilir biçimde kurabilmesini sağlamak.

- **`GH-11.01` · Esnek Kutu Düzenleyici Oyun UI Çerçevesi (`MtGameUi` 2.0):** Yüzde, piksel, en-boy oranı kilidi ve otomatik sarma destekli Flexbox benzeri yerleşim motoru; `16:9`, `16:10` (Steam Deck), `21:9` ultra geniş ve `9:20` dikey mobil ekranlara otomatik uyum.
- **`GH-11.02` · Zengin Hazır Oyun Bileşenleri ve Veri Bağlama:** 9-slice temalanabilir düğme, sürgü, açılır liste, sekme, sürükle-bırak envanter yuvası, radyal menü, sanal dokunmatik kumanda, sağlık/bekleme süresi çubuğu ve GPU makaslı sanallaştırılmış binlerce satırlık liste.
- **`GH-11.03` · Çok Kanallı MSDF + Dinamik Unicode Glif Atlası:** Tek bir küçük mesafe alanı atlasından her punto ve yakınlaştırma oranında jilet keskinliğinde yazı, dış kontur (stroke), yumuşak gölge ve parlama (glow) çizimi.
- **`GH-11.04` · Küresel Tipografi, BiDi (Sağdan Sola) ve Zengin Metin Etiketleri:** Tam UTF-8, Arapça/İbranice sağdan sola (RTL) şekillendirme, CJK kelime kırma kuralları ve daktilo diyalogları için `[color]`, `[wave]`, `[shake]`, `[rainbow]`, `[icon=gamepad_a]` satır içi zengin metin biçimlendirme.
- **`GH-11.05` · Dinamik Girdi İkonu Değiştirme (Auto Input Prompts):** Oyuncu klavyeden Xbox, DualSense veya Nintendo kumandasına dokunduğu anda tüm ekrandaki `"Press [Space]"` ipuçlarının gecikmesiz doğru kontrolcü düğme simgesine dönüşmesi.
- **`GH-11.06` · UI Geçiş Animasyonları ve Ses Bağlantıları:** Odaklanma, üzerine gelme, açılma ve kapanma durumları için bildirimli yay/easing geçiş şablonları ve otomatik UI ses olayı bağlaması.
- **`GH-11.07` · Evrensel Oyun Erişilebilirliği (a11y 2.0):** Kesintisiz 2D yönlü kumanda/klavye odak gezintisi, işletim sistemi ekran okuyucu (TTS) metin köprüsü, yüksek kontrast kipi, Daltonizm renk körlüğü düzeltme profilleri, ekran sarsıntısı/flaş sınırlayıcı, tek elle kontrol yeniden atama ve oyun hızı yardımcısı (%50–%100).
- **`GH-11.08` · Üretim Sınıfı Yerelleştirme (`i18n` 2.0):** CLDR dil bazlı çoğul kuralları (Türkçe, İngilizce, Rusça, Arapça, Lehçe vb.), adlandırılmış değişken yer tutucuları (`"{count} altın kazandın"`), yazı tipi geri dönüş zinciri, eksik/taşan çeviri tarayıcısı ve PO/XLIFF/CSV dışa-içe aktarma.
- **`GH-11.09` · Studio Görsel UI Tasarımcısı ve Çözünürlük Simülatörü:** HUD ve menü ekranlarını Studio içinde sürükle-bırak çapa (anchor) tutamaçlarıyla tasarlayıp tek tıkla `1080p`, `4K`, `Steam Deck 1280x800`, `Telefon Yatay/Dikey` ve `%150 Büyük Yazı` önizlemesinde doğrulama.
- **`GH-11.10` · Özel font yükleme ve çizim API'si:** Oyun TTF veya bitmap fontu dosyadan ya da bellekten yükler, ölçer ve çizer. Gömülü font yedek kalır. Eksik glif, bozuk dosya ve bellek yetersizliği durumu değiştirmez.

---

### Alan 12 · GPU Parçacık Sistemleri, 2D Görsel Efektler (VFX) ve Akışkan Şeritler <!-- GPU parçacıkları ve efektler -->

**Mimari sıçrama:** CPU üzerindeki `particles2` modülünü deterministik oynanış parçacıkları için korurken, yoğun görsel şölenler için Vulkan Compute tabanlı yüksek kapasiteli bir 2D VFX atölyesi eklemek.

- **`GH-12.01` · Vulkan Compute GPU Parçacık Simülatörü (`MtGpuParticles2D`):** GPU belleğinde yaşayan **500.000+ eşzamanlı parçacık**, türbülans/curl-noise kuvvet alanları, çekici/itici noktalar ve sıfır CPU-GPU geri okuma maliyetiyle dolaylı çizim.
- **`GH-12.02` · 2D SDF Sahne Çarpışmalı Parçacıklar ve Alt-Yayıcılar (Sub-Emitters):** Kıvılcımların, kovanların ve yağmur damlalarının sahnedeki duvar ve platformlardan gerçekçi sekmesi; ömrü biten veya yere çarpan parçacığın alt sıçrama/duman parçacıkları doğurması.
- **`GH-12.03` · 2D Şerit, Kılıç İzi ve Lazer Çizici (`MtRibbon2D`):** Hareket geçmişinden pürüzsüz Catmull-Rom şerit ağı üreten, UV kaydırmalı ve uçtan sönümlü kılıç savurma izi, füze duman kuyruğu, enerji ışını ve prosedürel dallanan şimşek çizici.
- **`GH-12.04` · Kalıcı Sahne Çıkartmaları ve Yüzey İzleri (`MtDecalLayer2D`):** Ayak izi, patlama yanığı, boya sıçraması ve mermi izlerini çizim çağrısı sayısını artırmadan karo/yüzey tamponlarına harmanlayıp zamanla solduran çıkartma katmanı.
- **`GH-12.05` · 2D Ortam ve Hava Durumu Sistemleri:** Kamera hızına duyarlı GPU yağmur/kar/kül katmanları, zemin üst kenarlarında dinamik su sıçraması/kar birikimi, 2D hareketli bulut gölgesi maskesi ve derinlik tabanlı atmosferik sis.
- **`GH-12.06` · Flipbook + Hareket Vektörü (Motion-Vector) Duman/Ateş Harmanlama:** Düşük kare sayılı patlama/ateş sprite atlaslarını optik akış hareket vektörü haritasıyla kareler arasında pürüzsüzce ara değerleyerek 120+ FPS'te ipeksi görsel efekt elde etme.
- **`GH-12.07` · Studio Gerçek Zamanlı VFX Düzenleyici:** Renk/boyut/hız-ömür eğrilerini (gradients & curves) oynatma moduna girmeden canlı tuval üzerinde düzenleme ve hazır VFX önayar kütüphanesi (*Ateş*, *Duman*, *Kıvılcım*, *Yağmur*, *Büyü*, *Konfeti*, *Toz*).
- **`GH-12.08` · `soft2d` ve Düşük Güçlü Cihaz Otomatik VFX Ölçekleme:** Compute shader bulunmayan ortamlarda (WASM Canvas2D / eski entegre GPU) aynı VFX tanımını otomatik seyreltilmiş CPU parçacık bütçesiyle görsel bütünlüğü bozmadan çalıştırma.

---

### Alan 13 · Evrensel Çoklu Platform Yayınlama — Web, Mobil, El Konsolları ve Mağaza Entegrasyonları <!-- Platformlara dağıtım -->

**Mimari sıçrama:** Kullanıcının kendi bilgisayarında çapraz derleyici kurmakla uğraşmadan tek tıkla tüm masaüstü, web, mobil ve el konsolu ekosistemlerine mağazaya yüklenmeye hazır paket üretebilmesi.

- **`GH-13.01` · Önceden Derlenmiş Dışa Aktarım Şablonları (Export Templates) ve Tek Tıkla Yayın Sihirbazı:** Her Mathot sürümüyle birlikte sunulan imzalı `mathot-player` hedef ikililerini kullanıcının pişirilmiş `.pak` verisi ve simgesiyle saniyeler içinde birleştiren Studio dışa aktarım penceresi (derleyici gerektirmeden Windows'tan Linux/macOS/Web/Android paketi üretme!).
- **`GH-13.02` · Evrensel Studio Projesi → WebAssembly / Itch.io Paketleme:** Yalnızca C23 vitrin oyunlarını değil, Studio'da yapılmış herhangi bir projeyi (`.mtproj` + varlıklar + Mathot Script) tek komutla <2 saniyede açılan, mobil tarayıcı uyumlu HTML5 ZIP olarak paketleme.
- **`GH-13.03` · WebGPU + WASM SIMD128 + IndexedDB Modern Web Çalışma Zamanı:** Tarayıcıda `soft2d` yedeğinin üstüne tam donanım hızlandırmalı **WebGPU** 2D ışık/shader arka ucu, WebAudio düşük gecikmeli DSP çıkışı ve IndexedDB kalıcı oyuncu kayıt senkronizasyonu.
- **`GH-13.04` · Android (NDK + Vulkan 1.3 / GLES3 Yedekli APK & Play Store AAB):** Çoklu dokunmatik jestler, dokunsal geri bildirim (haptics), ekran çentiği (cutout/safe-area) sorgusu, arka plana atıldığında anında Vulkan yüzey kurtarma ve `arm64-v8a` + `x86_64` çift ABI paketleme.
- **`GH-13.05` · iOS ve iPadOS (MoltenVK / Metal Paket Üretici):** Xcode projesi veya önceden imzalanabilir `.ipa` şablonu, Game Controller çerçevesi (MFi/Xbox/DualSense), iCloud kayıt kancası ve ProMotion 120 Hz uyarlanabilir kare hızı.
- **`GH-13.06` · macOS Universal Binary (`arm64` + `x86_64` `.app` & `.dmg`):** Apple Silicon ve Intel Mac'lerde doğal çalışan birleşik uygulama paketi, kod imzalama / notarization otomasyon betiği ve Retina yüksek DPI ölçekleme.
- **`GH-13.07` · Linux Taşınabilir Dağıtım ve Steam Deck "Verified" Standardı:** Eski glibc uyumlu bağımsız `AppImage` + `Flatpak` manifest üretici, `1280x800` okunabilir UI doğrulaması, sanal ekran klavyesi çağrısı, uyku/uyanma (suspend/resume) ses-GPU dayanıklılığı ve pil tasarrufu kare sınırlayıcısı.
- **`GH-13.08` · İsteğe Bağlı Saf C Mağaza Köprüsü (`MtStoreApi` — Steamworks / GOG / Epic):** Çekirdeği tescilli SDK'lara bağımlı kılmadan dinamik yüklenen (`dlopen`/`LoadLibrary`) temiz C eklentisiyle Başarımlar (Achievements), Bulut Kayıt (Cloud Save), Liderlik Tabloları, Zengin Durum (Rich Presence) ve Steam Input desteği.
- **`GH-13.09` · Konsol Donanım Soyutlama Katmanı (`MtPlatformHal`):** Kapalı konsol SDK'larının (Nintendo Switch, PlayStation, Xbox) NDA kapsamındaki dosya, bellek, iş parçacığı, kontrolcü ve grafik bağlamlarını ana açık kaynak ağacını kirletmeden ayrı özel arka uç olarak takabilmeye hazır temiz HAL sınırı.
- **`GH-13.10` · Her masaüstü sistemi için tek motor dağıtımı:** Windows x64, Linux x64 ve macOS arm64 için Studio, Player ve SDK içeren birer arşiv doğrulanır. Örnekler Yörünge Lab üzerinden sağlanır.

---

### Alan 14 · Varlık Boru Hattı (Asset Pipeline 2.0), Sıkıştırılmış `.pak v2` ve Modlama Desteği <!-- Varlıklar ve modlama -->

**Mimari sıçrama:** On binlerce görsel, ses ve harita içeren büyük ticari 2D projelerde bile saniyeler süren artımlı paketleme, anında diskten akış ve güvenli oyuncu modlama ekosistemi kurmak.

- **`GH-14.01` · İçerik Adresli Artımlı Varlık Pişirici (`MtAssetCooker`):** Her kaynak dosyanın `XXH3-128` özeti ve içe aktarma ayarlarını (`meta`) izleyen, yalnızca değişen varlıkları tüm CPU çekirdeklerinde paralel pişiren önbellekli derleme boru hattı.
- **`GH-14.02` · Otomatik Atlas Paketleme, Şeffaf Kenar Kırpma ve Piksel Kanaması (Pixel Extrusion):** Yüzlerce ayrı sprite'ı MaxRects algoritmasıyla çok sayfalı atlaslara yerleştiren, boş şeffaf pikselleri kırpıp orijinal pivotu koruyan ve kenar piksellerini dışa kopyalayarak yakınlaştırma/döndürme sırasında karo çizgisi sızıntısını (atlas bleeding) kesin olarak bitiren işlemci.
- **`GH-14.03` · `.pak v2` Blok Sıkıştırmalı ve Bellek Eşlemeli Arşiv Biçimi:** `.pak v1` geriye uyumluluğunu koruyarak `LZ4` (ultra hızlı açma) ve `Zstd` (yüksek oranlı dağıtım) yığın sıkıştırması, `mmap` sıfır kopya doğrudan okuma ve 64-bit (>4 GB) arşiv desteği.
- **`GH-14.04` · Katmanlı Sanal Dosya Sistemi (VFS — Yama, DLC ve Mod Önceliği):** `base.pak` üzerine yalnızca değişen dosyaları içeren küçük `patch_2_0_1.pak`, `dlc_winter.pak` ve `mods/*.pak` arşivlerini deterministik öncelik sırasıyla bindirebilme.
- **`GH-14.05` · Ed25519 Paket Bütünlük İmzası ve Bozulma Koruması:** Yayınlanan `.pak v2` arşivlerinin ve yama paketlerinin kriptografik imzayla doğrulanması ve bozuk blok tespitinde çökmeden güvenli hata ekranına düşmesi.
- **`GH-14.06` · Birinci Sınıf Güvenli Oyun Modlama (Modding) Çerçevesi:** Oyuncuların yeni karolar, karakter görünümleri, çeviri paketleri, JSON/TOML veri tabloları ve kum havuzlu `script_vm` betikleriyle mod üretebilmesi; mod manifestosu (`mod.toml`), sürüm uyumluluk kontrolü ve mod yükleme sırası arayüzü.
- **`GH-14.07` · Kullanılmayan Varlık Süpürücü ve Boyut Bütçesi Analizörü:** Paketleme sırasında hiçbir sahne, kural veya betik tarafından referans verilmeyen ölü varlıkları tespit edip dışlayan ve en çok yer kaplayan 20 varlığı görsel ağaç haritasıyla raporlayan CLI/Studio aracı (`mathot_cli.py check bundle-size`).
- **`GH-14.08` · Üçüncü Parti Lisans ve Atıf Otomasyonu 2.0:** Kullanıcının projesine eklediği varlıkların `.meta` dosyalarındaki lisans/yazar bilgilerini tarayıp dışa aktarılan oyunun içine eksiksiz `CREDITS.txt` ve `LICENSES/` dizini olarak otomatik derleme.

---

### Alan 15 · Gözlemlenebilirlik, Canlı Telemetri, Zaman Yolculuklu Hata Ayıklama ve Profilleme <!-- Hata ayıklama ve profilleme -->

**Mimari sıçrama:** Geliştiricinin "oyun neden tek bir karede takıldı?" veya "bu fizik hatası 10 saniye önce nasıl oluştu?" sorularını harici araç kurmadan doğrudan Studio içinde saniyeler içinde yanıtlaması.

- **`GH-15.01` · Studio Yerleşik CPU + Vulkan GPU Kare Profilleyicisi (Flamegraph):** Her iş parçacığının görev sürelerini ve `VkQueryPool` donanım GPU zaman damgalarını mikro-saniye hassasiyetinde alev grafiği olarak çizen sıfır tahsisli yerleşik profilleyici (mevcut isteğe bağlı Tracy kancalarıyla uyumlu).
- **`GH-15.02` · Zaman Yolculuklu Hata Ayıklama (Time-Travel Frame Scrubbing):** Play Mode sırasında oyunu durdurup son 600–3.600 karelik deterministik halka tampondan zaman kaydırıcısıyla kare kare **geriye sarma**, herhangi bir karedeki tüm düğüm/fizik/betik değişkenlerini inceleme ve bir değeri değiştirip aynı girdilerle geleceği yeniden oynatma.
- **`GH-15.03` · Görsel Çizim Hata Ayıklama Modları (Overdraw, Batch Break, Light/Collider Heatmap):** Tek tuşla ekranı aşırı çizim ısı haritasına (overdraw), toplu çizim bölünme nedenlerine (batch-break inspector), SDF gölge mesafesine, fizik temas vektörlerine veya ses oklüzyon ışınlarına geçirme.
- **`GH-15.04` · Canlı Bellek ve Havuz Doluluk Gösterge Paneli:** Arena, tutamaç havuzu, doku VRAM tahsisleri (`alloc.c` blok haritası), ses halka tamponları ve betik VM yığın kullanımını gerçek zamanlı grafiklerle izleme; yüksek su izi (high-water mark) uyarıları.
- **`GH-15.05` · Ağ Üzerinden Uzak Cihaz Telemetrisi ve Canlı Parametre Ayarı:** Telefon, Steam Deck veya ikinci bilgisayarda çalışan `mathot-player`'a yerel ağdan bağlanarak hem canlı kare/bellek telemetrisi okuma hem de yerçekimi, hız, ışık rengi gibi oyun sabitlerini cihazda anında değiştirme.
- **`GH-15.06` · Otomatik Tekrar Üretilebilir Çökme / Hata Kapsülü (`repro-bundle.zip`):** Beklenmeyen bir başarım/doğrulama hatasında veya oyuncunun "Hata Bildir" kısayolunda son 300 karenin girdi tekrarı, başlangıç dünya anlık görüntüsü, donanım/sürücü bilgisi ve son log satırlarını tek küçük ZIP dosyasına paketleme (gizli kişisel yol içermeden).
- **`GH-15.07` · Oyun İçi Geliştirici Konsolu 2.0 (`~` Tuşu):** Otomatik tamamlamalı komut satırı, canlı CVar (yapılandırma değişkeni) değiştirme, sahne atlama, ölümsüzlük/hız çarpanı hile kancaları ve Release derlemelerinde derleme zamanında tamamen sökülebilme garantisi.
- **`GH-15.08` · Karşılaştırmalı Profil Farkı (`mathot_cli.py profile-diff`):** İki farklı commit veya iki farklı sahne sürümü arasındaki p50/p95/p99 kare sürelerini, çizim çağrısı sayısını ve RAM ayak izini yan yana karşılaştırıp gerilemeleri işaretleyen CLI komutu.

---

### Alan 16 · Otomatik Kalite Güvencesi, Fuzzing, Biçimsel Sağlamlık ve Performans Kapıları <!-- Kalite ve performans -->

**Mimari sıçrama:** Mathot 2.0'daki güçlü test kültürünü (CTest + ASan/LSan/UBSan + Studio UI testleri), bozuk/kötücül girdi dosyalarına ve uzun süreli çalışma hatalarına karşı matematiksel düzeyde sarsılmaz bir güvenlik ağına yükseltmek.

- **`GH-16.01` · Sürekli Ayrıştırıcı ve Baytkod Fuzzing Korpusu (LibFuzzer):** `.mtproj`, `.mtscene`, `.pak`, `.meta`, `.timeline`, `.audio`, `.input`, `.ui`, TOML, PNG/ses başlık okuyucuları, `script_vm` baytkod doğrulayıcısı ve ağ paketi çözücüleri için en az 10 milyon mutasyonluk sıfır çökme / sıfır UB / sıfır zaman aşımı fuzzing hedef seti.
- **`GH-16.02` · Otonom Oyun Oynayan Test Botları (Headless Gameplay Bots):** Vitrin oyunlarını ve şablon projeleri kural/keşif tabanlı botlarla başsız kipte 100.000+ kare yüksek hızda oynayıp harita dışına düşme (`NaN`/`Inf` koordinat), yumuşak kilitlenme (soft-lock) ve bellek artışını otomatik yakalayan test koşucusu.
- **`GH-16.03` · Çapraz Çizici Algısal Altın Görüntü Eşliği (`soft2d` ↔ Lavapipe ↔ Fiziksel GPU):** Sabit test sahnelerinin yazılım çizicisi ve Vulkan arka ucu çıktıları arasında yapısal benzerlik (SSIM / FLIP) eşliğini CI'da otomatik doğrulama.
- **`GH-16.04` · Otomatik Performans Gerileme Bekçisi (CI Benchmark Gate):** Fizik, ECS, uzamsal hash, betik VM, harita görünürlük ve yazılım çizici mikro-kıyaslamalarını her PR'da çalıştırıp taban çizgisinden anlamlı sapmaları raporlayan istatistiksel ölçüm kapısı.
- **`GH-16.05` · ThreadSanitizer (TSan) ve MemorySanitizer (MSan) CI Matrisi:** Çok iş parçacıklı `jobs`, ses geri çağırma iş parçacığı ve varlık akışı yollarında veri yarışlarını ve başlatılmamış bellek okumalarını sıfırlayan ek sanitizer profilleri.
- **`GH-16.06` · Özellik Tabanlı (Property-Based) ve Durum Makinesi Rastgele Testleri:** `pool`, `spatial2`, `physics2`, `save` sürüm göçü ve Studio `Undo/Redo` geçmişi üzerinde rastgele 50.000 işlem dizisi uygulayıp her adımdan sonra veri yapısı değişmezlerini (`invariants`) ve `Undo -> Redo` kimlik özelliğini doğrulama.
- **`GH-16.07` · Hata Enjeksiyonu (Fault Injection — OOM & Disk Dolu Simülasyonu):** Özel test ayırıcısıyla her `malloc`/arena sınırı ve dosya yazma noktasında yapay `OUT_OF_MEMORY` ve `ENOSPC` hatası tetikleyerek kısmi kayıt bozulması veya bellek sızıntısı olmadığını kanıtlama.
- **`GH-16.08` · 72 Saatlik Kararlılık (Soak) ve Sıcak Yeniden Yükleme Dayanıklılık Sertifikası:** Sahne geçişi, varlık yenileme, ses cihazı değişimi, pencere yeniden boyutlandırma ve C23 hot-reload döngüsünü binlerce kez tekrarlayan uzun süreli sıfır sızıntı/sıfır tutamaç tükenmesi testi.

---

### Alan 17 · Yapay Zekâ Destekli Yerel Üretim Araçları ve Ajan Dostu (Agent-Native) Motor Mimarisi <!-- Ajanlar ve otomasyon -->

**Mimari sıçrama:** Mathot'u hem insan geliştiriciler hem de otonom yapay zekâ kodlama ajanları (OpenBot, Claude Code, Codex, Cursor vb.) tarafından sıfır sürtünmeyle sürülebilen dünyanın ilk **birinci sınıf Agent-Native C23 2D oyun motoru** yapmak.

- **`GH-17.01` · Yerleşik MCP (Model Context Protocol) ve JSON-RPC Sunucusu (`mathot_cli.py mcp`):** Bir yapay zekâ ajanının çalışan Studio'ya veya başsız proje çekirdeğine bağlanıp sahne ağacını okuması, düğüm/karo/kural/betik eklemesi, oyunu N kare koşturması, ekran görüntüsü alması ve tanı hatalarını sorgulaması için standartlaştırılmış araç şeması.
- **`GH-17.02` · Atomik ve Şemalı Sahne İşlem Dili (`mathot_cli.py scene apply`):** Ajanların ve toplu betiklerin ham `.mtscene` sağlama toplamlarıyla uğraşmadan JSON/TOML yama komutlarıyla (`add_node`, `paint_tiles_rect`, `bind_rule`, `set_collider`, `validate`) geri alınabilir ve tip doğrulamalı sahne değişiklikleri yapabilmesi.
- **`GH-17.03` · Başsız Görsel ve Anlamsal Doğrulama Çıktısı (`--inspect-frame-json`):** Herhangi bir karede ekrandaki tüm görünür düğümlerin ekran uzayı kutularını, UI metin kırpılma/çakışma durumunu, FPS/bellek sayaçlarını ve PNG ekran görüntüsünü tek komutta üreterek ajanların kendi yaptığı oyunu gözüyle doğrulayabilmesi.
- **`GH-17.04` · Yerel / Çevrimdışı Akıllı Yardımcı Araçlar (Sıfır Bulut Zorunluluğu):** Şeffaf PNG alfasından otomatik sıkı konveks çarpışma poligonu ve 9-slice sınırı çıkarıcı, Sobel/yükseklik tabanlı otomatik 2D sprite normal-map tahminleyici ve renk paleti uyum denetçisi.
- **`GH-17.05` · Akıllı Sahne Doktoru ve Otomatik Onarım Önerileri (`Diagnostics 2.0`):** Eksik varlık, erişilemeyen platform yüksekliği, sonsuz döngü riski taşıyan kural, çakışan Z-sırası, aşırı büyük sıkıştırılmamış doku veya düşük kontrastlı UI metnini tespit edip tek tuşla (`Shift+F3` ailesi) otomatik onaran kural tabanlı sahne denetçisi.
- **`GH-17.06` · Doğal Dilden Başlangıç Sahnesi ve Prototip İskeleti Üretici:** Şemalı `scene apply` altyapısını kullanarak metin tanımından (*"3 platformlu, çift zıplamalı, 5 toplanabilir yıldızlı ve çıkış kapılı mağara bölümü"*) saniyeler içinde oynanabilir, kuralları bağlı başlangıç sahnesi kuran şablon sentezleyici.
- **`GH-17.07` · Ajanlar İçin Tek Dosyalık Bağlam Özeti (`llms.txt` & `sdk-manifest.json`):** Her sürümde genel C23 API'sini, `mathot_sdk2d.h` işlevlerini, Mathot Script dilbilgisini ve CLI komutlarını yapay zekâ modellerinin tek okumada hatasız kod üretebileceği yoğunlukta otomatik dışa aktarma.
- **`GH-17.08` · Deterministik Hata Yeniden Üretim ve Ajan Otomatik Yamalama Döngüsü:** `repro-bundle.zip` hata kapsülünü doğrudan birim testine dönüştürüp (`mathot_cli.py repro-to-test`) düzeltmenin hatayı kapattığını matematiksel olarak doğrulayan kapalı çevrim akış.

---

### Alan 18 · Tür Şablonları, Örnek Oyun Kütüphanesi ve Etkileşimli Öğrenme Ekosistemi <!-- Şablonlar ve öğrenme -->

**Mimari sıçrama:** Hiç oyun motoru kullanmamış bir öğrencinin de deneyimli bir C programcısının da dakikalar içinde kendi türüne uygun çalışan bir temel üzerinden üretime başlayabilmesi.

- **`GH-18.01` · 12 Üretim Kalitesinde Tür Başlangıç Şablonu (`mathot_cli.py new`):** Mevcut `blank`, `platformer`, `topdown` şablonlarını **12 tam türe** çıkarma: *Metroidvania*, *Roguelike Dungeon*, *2D Rollback Fighter*, *Bullet-Hell Arena*, *Tower Defense*, *Physics Puzzle*, *Cozy Top-Down RPG*, *Rhythm Action*, *Visual Novel / Narrative*, *Twin-Stick Co-op*, *Deckbuilder* ve *Endless Runner*.
- **`GH-18.02` · Tarayıcı İçi Canlı Kod + WebAssembly Oyun Alanı (Mathot Playground):** Dokümantasyon sitesinin içinde sunucu gerektirmeden çalışan, kullanıcının örnek Mathot Script / sahne parametrelerini tarayıcıda değiştirip sağ taraftaki WebAssembly tuvalinde anında sonucu gördüğü etkileşimli öğrenme alanı.
- **`GH-18.03` · "Sıfırdan Yayına Mathot 2D Kitabı" (İngilizce Tam Sürüm):** Hiç bilmeyen birini boş klasörden başlatıp görsel tasarım, animasyon, ses, C23/Script kodlama, performans optimizasyonu ve Itch.io/Steam yayınına kadar götüren 15 bölümlük yapılandırılmış açık kaynak kitap.
- **`GH-18.04` · Mathot 2D Tarif Defteri (*50+ Problem-Çözüm Tarifi*):** *"Coyote time nasıl eklenir?"*, *"Ekran sarsıntısı ve hit-stop nasıl yapılır?"*, *"2D meşale gölgesi nasıl kurulur?"*, *"Envanter kaydı sürüm göçü nasıl yazılır?"* gibi tek sayfalık kopyala-çalıştır mikro örnekler.
- **`GH-18.05` · Vitrin Oyunları Mimari Otopsi Rehberleri:** `star_courier`, `sky_jumper`, `nova_swarm` ve yeni eklenecek tam kapsamlı çok sahneli bayrak gemisi oyununun (*Flagship Vertical Slice*) kare bütçesi, veri düzeni ve tasarım kararlarını satır satır açıklayan vaka analizleri.
- **`GH-18.06` · CC0 Başlangıç Varlık Paketi (Starter Asset Pack):** Şablon projelerde ve eğitimlerde telif kaygısı olmadan ticari oyunlarda bile kullanılabilecek temiz piksel sanatı karoları, karakter animasyon sayfaları, UI 9-slice temaları, MSDF yazı tipleri ve QOA/WAV ses efektleri.
- **`GH-18.07` · 1.x / Diğer 2D Motorlardan Göç Kılavuzları:** Raylib, SDL2/SDL3 ham C, Love2D ve Godot 2D'den gelen geliştiriciler için kavram eşleştirme tabloları (*Godot Node2D / Signal / TileMapLayer → Mathot karşılığı*).
- **`GH-18.08` · Her Belge Kod Örneğinin CI'da Otomatik Derlenmesi (Doctest Disiplini):** Rehberlerdeki ve tarif defterindeki tüm C23 ve CLI kod bloklarının CI tarafından otomatik ayıklanıp gerçek SDK'ya karşı derlenerek belgelerin asla eskimesinin (doc-rot) önlenmesi.

---

### Alan 19 · Ekosistem, Paket Yöneticisi, Açık Standart Köprüleri ve Topluluk Altyapısı <!-- Ekosistem ve paket yönetimi -->

**Mimari sıçrama:** Mathot'u kapalı bir ada olmaktan çıkarıp sanatçıların ve programcıların halihazırda sevdiği açık araçlarla gerçek zamanlı konuşan ve tek komutla kurulan bir ekosisteme dönüştürmek.

- **`GH-19.01` · Tek Komutluk Taşınabilir Kurulum ve Sürüm Yöneticisi (`mathotup` / Paket Yöneticileri):** Windows (`winget` / taşınabilir ZIP), macOS (`brew`), Linux (`tar.gz` / `Flatpak` / `Arch AUR`) ve CMake `FetchContent` üzerinden sıfır el ile bağımlılık derlemesiyle 30 saniyede kurulum.
- **`GH-19.02` · Kilit Dosyalı Hafif Eklenti ve Modül Yöneticisi (`mathot_cli.py pkg`):** Harici C23 oyun/editör eklentilerini, gölgelendirici kütüphanelerini ve şablon paketlerini `mathot-lock.toml` içindeki `SHA-256` özetleriyle deterministik ve çevrimdışı önbellekli olarak projeye dahil etme.
- **`GH-19.03` · Doğrudan `.aseprite` Canlı Bağlantısı (Zero-Export Art Workflow):** Sanatçı Aseprite dosyasını kaydettiği anda katman görünürlüklerini, animasyon etiketlerini (`Frame Tags`), vuruş kutusu dilimlerini (`Slices`) ve renk paletini arka planda otomatik atlaslayıp çalışan oyunda canlı güncelleme.
- **`GH-19.04` · Tiled, LDtk, TexturePacker ve Audacity/Reaper İşaretçi Köprüleri:** Endüstri standardı açık 2D dosya biçimlerini kayıpsız içe aktarma; ses dosyalarındaki WAV `cue` / döngü noktalarını (`loop_start`, `loop_end`) uyarlanabilir müzik motoruna otomatik bağlama.
- **`GH-19.05` · Harici Dil Bağlamaları İçin Kararlı Saf C ABI (`libmathot_capi`):** Çekirdek %100 saf C23 kalırken, topluluğun Zig, Rust, Odin, Lua veya Python üzerinden Mathot çekirdeğini gömülü kütüphane olarak bağlayabilmesini sağlayan otomatik üretilmiş düz C ABI tanımlayıcısı (`mathot_api.json`).
- **`GH-19.06` · Game Jam Hızlı Başlatma ve Tek Tıkla Teslim Modu (`mathot_cli.py jam`):** 48 saatlik oyun maratonları için başlangıç menüsü, ses/erişilebilirlik ayarları, duraklatma ekranı, tam ekran geçişi, geçiş efektleri ve Itch.io sayfa kapak/ZIP şablonu hazır gelen özel yarışma profili.
- **`GH-19.07` · Canlı Dokümantasyon ve Örnek Vitrin Barındırma Otomasyonu:** Her kararlı sürüm etiketinde (`v2.x.y`) sürüm ayrımlı API referansını, etkileşimli İlerleme Haritasını (`docs/atlas/`) ve tarayıcıda oynanabilir vitrin oyunlarını otomatik olarak statik web portalına yayımlama.
- **`GH-19.08` · İngilizce ürün yüzeyi ve tek belge sitesi:** UI, CLI, README, API, katkı belgeleri ve sürüm notları İngilizcedir. Pages rehberleri ve Doxygen çıktısını birleştirir. Türkçe yalnız iç takipte kullanılır.

---

### Alan 20 · Mathot 3.0 Ufku — 2.5D Hibrit Derinlik (HD-2D), Yüksek Frekanslı Sunum ve Ticari Ölçek <!-- 2.5D ve ticari ölçek -->

**Mimari sıçrama:** Saf 2D motor kimliğini ve sadeliğini asla 3B motor karmaşasına kurban etmeden, modern ticari 2D başyapıtlarda (*HD-2D*, izometrik derinlikli aksiyon, dev simülasyonlar) aranan derinlik ve donanım sınırlarını açmak.

- **`GH-20.01` · İsteğe Bağlı 2.5D Derinlik ve Perspektif Parallax Kamerası (*HD-2D Kipi*):** 2D sahne iş akışını koruyarak katmanlara gerçek `Z` derinliği verme, hafif perspektif kamera izdüşümü, alan derinliği bulanıklığı (Depth-of-Field tilt-shift) ve `Z`-tamponlu piksel-hassas sprite kesişimi.
- **`GH-20.02` · 2.5D Yükseklik Haritalı Gölgeler ve Eğimli Düzlem Kartları (Billboard & Ground Planes):** Yatay zemin karoları üzerinde dikey duran 2D karakter sprite'larının güneş/meşale açısına göre zemine ve duvarlara uzun, perspektif doğru 2.5D gölge ve su yansıması düşürmesi.
- **`GH-20.03` · HDR10 / Geniş Renk Gamı (Rec.2020 / Display P3) Sunum Boru Hattı:** OLED Steam Deck, modern HDR monitörler ve telefon ekranlarında neon mermilerin, büyü efektlerinin ve gün batımı ışıklarının SDR kırpılması olmadan gerçek yüksek dinamik aralıkta parlaması.
- **`GH-20.04` · Ultra Düşük Gecikmeli Girdi-Foton (`Input-to-Photon`) Boru Hattı:** Rekabetçi dövüş, ritim ve bullet-hell oyunları için `<1 kare` girdi örnekleme, Vulkan sunum zamanlaması (`VK_GOOGLE_display_timing` / `VK_EXT_present_timing`) ve `240/360 Hz` sabit simülasyon ara değerlemesi.
- **`GH-20.05` · Büyük Ticari Projeler İçin Çoklu Ekip ve Büyük Depo Ölçeklenebilirliği:** `1.000+` sahne, `50.000+` varlık ve `10+` eşzamanlı geliştiricili projelerde `<500 ms` Studio proje açılışı (tembel varlık indeksleme + bellek eşlemeli önbellek) ve alt-sahne referanslama (sub-scene instancing).
- **`GH-20.06` · Bulut Kayıt Çakışma Çözücüsü ve Kriptografik İlerleme Koruması:** Çevrimdışı Steam Deck ile masaüstü bilgisayar arasındaki kayıt çakışmalarını zaman damgası, oynama süresi ve oyun ilerleme yüzdesi özetiyle kullanıcıya veya otomatik birleştiriciye sunan kayıt katmanı.
- **`GH-20.07` · Uzun Ömürlü Geriye Uyumluluk ve Otomatik Proje Göç Aracı (`mathot_cli.py migrate`):** `2.0` projelerinin `2.x` ve `3.0` sürümlerine yükseltilirken sahne, kural, kayıt ve C23 SDK şemalarını veri kaybı olmadan tek komutla yükselten, yedekli ve doğrulama testli göç motoru.
- **`GH-20.08` · Tam Kapsamlı Bayrak Gemisi Oyun (*Mathot Flagship Vertical Slice*):** Yukarıdaki tüm ileri sistemleri (Render Graph ışık/gölge, iskelet/IK, yıkılabilir fizik, uyarlanabilir müzik, rollback co-op, MSDF diyalog ve `.pak v2` mod desteği) tek bir cilalı, açık kaynaklı 2D oyunda kanıtlayan referans yapım.
- **`GH-20.09` · Sıfır Regresyonlu 3.0 Ticari Üretim Sertifikası:** Linux, Windows, macOS, WebGPU/WASM, Android ve iOS hedeflerinin tamamında otomatik performans, sanitizer, fuzzing, erişilebilirlik, lisans ve 72 saatlik soak kapılarını eksiksiz geçen uzun süreli destek (LTS) sürümü.

---

## 4. Nicel Başarı Ölçütleri ve Performans Bütçesi Matrisi

Her ileri seviye hedef, öznel beğeniyle değil aşağıdaki sert mühendislik bütçeleriyle ölçülür:

| Ölçüt | Mathot 2.0 Tabanı | Yeni Dönem Hedef Bütçesi (`2.x` → `3.0`) | Doğrulama Yöntemi |
|---|---|---|---|
| **Dinamik Sprite Çizim Kapasitesi** | Kalıcı descriptor toplu çizim | **≥ 250.000 sprite/kare @ 60 FPS** (orta sınıf masaüstü Vulkan GPU) | `perf.benchmark` + GPU timestamp sorgusu |
| **GPU Parçacık Kapasitesi** | CPU sabit havuz | **≥ 500.000 çarpışmalı parçacık @ 60 FPS** | `MtGpuParticles2D` stres sahnesi |
| **Aktif ECS Varlık Simülasyonu** | `50.000` düğüm editör ölçek testi | **≥ 100.000 aktif varlık < 1,5 ms CPU/kare** | `MtWorldECS` + `MtJobGraph` kıyaslaması |
| **Sıcak Döngü Yığın Tahsisi (`malloc`)** | Sahne sabitlendiğinde düşük | **0 tahsis / kare** (fizik, çizim, ses, AI, betik, ağ) | Özel sayıcı ayırıcı kapısı |
| **Rollback Geri Sarma + Yeniden Simülasyon** | Tek yönlü `net_replay` | **8 kare geri sarma + yeniden simülasyon < 0,8 ms** | `MtRollbackSession` + desync fuzz testi |
| **C23 / Betik Sıcak Yeniden Yükleme** | Temel `hot_reload` | **< 50 ms** derleme sonrası durum koruyarak canlı geçiş | Şema göçlü hot-reload entegrasyon testi |
| **Büyük Proje Studio Soğuk Açılış** | Küçük-orta proje anlık | **50.000 varlıklı projede < 500 ms** etkileşime hazır pencere | Tembel indeksleme ölçek testi |
| **Bağımsız WebAssembly Başlangıç Paketi** | `star_courier` ~40 KB sıkıştırılmış | **Çekirdek + çalışma zamanı < 500 KB gzip/brotli**, < 1,5 sn ilk kare | `package wasm` boyut bekçisi |
| **Yetkili Sunucu Bellek Ayak İzi** | Yok | **Oturum başına < 5 MB RAM**, sıfır GPU bağımlılığı | `mathot-server` 72 saatlik soak testi |
| **Ayrıştırıcı ve Baytkod Güvenliği** | Sınır ve sağlama toplamı kontrolleri | **10.000.000+ fuzz girdisinde 0 çökme, 0 UB, 0 sızıntı** | LibFuzzer + ASan/UBSan korpusu |

---

## 5. Uygulama Yönetişimi ve Dalga Kabul Protokolü

Her hedef [atlas güncelleme kurallarına](atlas/README.md) göre tanımlandığı anda README çubuklarına eklenir. Uygulama dalgalar hâlinde ilerler.

1. **Atomik Dalga Paketleri:** Her geliştirme dalgası bu belgedeki hedeflerden birbiriyle uyumlu `1–3` hedef kimliğini (`ör. GH-07.01 + GH-06.03`) seçer ve [Dalga Kuyruğuna](DALGA_KUYRUGU.md) işler.
2. **Tasarım ve ABI Kontrolü:** Genel bir başlık (`include/mathot/`) veya [`mathot_sdk2d.h`](../assets/editor/mathot_sdk2d.h) değişecekse geriye uyumluluk ve `examples/consumer` tüketici testi ilk adımda planlanır.
3. **Çift Yollu Test Zorunluluğu:** Her yeni hedef hem normal başarı yolunu hem de bozuk girdi / kapasite aşımı / sınır değeri (`NaN`, `Inf`, `INT32_MAX`, `OUT_OF_MEMORY`) hata yollarını kapsayan otomatik birim veya Studio entegrasyon testiyle birlikte teslim edilir.
4. **Tam CI ve Kalite Kapısı:** `kalite-kontrol.py`, `belge-kontrol.py`, `clang-format`, `clang-tidy`, `Debug`, `Release`, `ASan/LSan`, `UBSan`, `Windows`, `macOS` ve `WebAssembly` iş akışları yeşile dönmeden bir sonraki hedefe geçilmez.
