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
[Test ve kalite planı](KALITE.md) onaylandı. Sırada önerilen dizinleri,
modül bağımlılıklarını ve geliştirme yol haritasını kesinleştirmek var.
Yarım kod işi veya eksik varlık yok. CI belgeleri ve kod biçimini denetler. Motor derlemesi henüz yok.

İlk deneme önerisi, oyundan bağımsız bir SDL3 penceresinde Vulkan ile tek
renk sunup yeniden boyutlandırmayı sınamak. Linux ve Windows sonuçlarını
ayrı kaydet. Kullanıcı onayı gelene kadar tasarımda kal.
