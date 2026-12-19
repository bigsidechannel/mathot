# Projeye dönüş

Tasarım görüşmesi sürüyor. İlk uygulama adımı için karar bekleniyor.
Prosedürel C temeli, başlangıçta standart bellek yönetimi ve
`Mt` / `mt_` / `MT_` adlandırması [taslakta](TASLAK.md) onaylandı.
ECS, arena ve havuz ilk sürümün kapsamı dışında.

[Çalışma zamanı kararları](TASLAK.md) onaylandı. Eylem eşleme, sabit
fizik adımı, sahne yönetimi ve TOML henüz uygulanmadı.
[Grafik mimarisi](GRAFIK.md) onaylandı. Çizim kuyruğu, komut kopyalama,
ertelenmiş silme, 2D kamera ve oyun arayüzü tasarıma işlendi.
[Ses, dosya sistemi ve varlık yönetimi](VARLIKLAR.md) tasarıma işlendi.
[Test ve kalite planı](KALITE.md) onaylandı.

[Mimari](MIMARI.md) ve [yol haritası](YOL_HARITASI.md) hazır.
Yarım kod işi yok. Motor henüz derlenebilir değil. CI belge, sürüm ve
biçim denetimleri yapıyor.

Kullanıcı uygulamaya geçmeyi istediğinde önce [#1](https://github.com/bigsidechannel/mathot/issues/1)
kapsamında statik hedefi ve genel başlıkla çalışan sürüm örneğini doğrula.
Pencere #4, Vulkan denemesi #7 kapsamındadır. Uygulama onayı gelene
kadar tasarımda kal.
