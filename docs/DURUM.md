# Projeye dönüş

Tasarım görüşmesi sürüyor. İlk uygulama adımı için karar bekleniyor.
Prosedürel C temeli, başlangıçta standart bellek yönetimi ve
`Mt` / `mt_` / `MT_` adlandırması [taslakta](TASLAK.md) onaylandı.
ECS, arena ve havuz ilk sürümün kapsamı dışında.

[Çalışma zamanı kararları](TASLAK.md) onaylandı. Eylem eşleme, sabit
fizik adımı, sahne yönetimi ve TOML henüz uygulanmadı.
[Grafik mimarisi](GRAFIK.md) onaylandı. Sırada kare boyunca çizim verilerinin
ve doku kimliklerinin sahipliğini netleştirmek var.
Yarım kod işi veya eksik varlık yok. CI belgeleri ve kod biçimini denetler. Motor derlemesi henüz yok.

İlk deneme önerisi, oyundan bağımsız bir SDL3 penceresinde Vulkan ile tek
renk sunup yeniden boyutlandırmayı sınamak. Linux ve Windows sonuçlarını
ayrı kaydet. Kullanıcı onayı gelene kadar tasarımda kal.
