# 004 · Sınırlı iş kuyruğu ve kapanış

29 Aralık 2026 · Kabul edildi

[01.09 ölçütü](../atlas/kriterler.tsv) için [jobs](../../src/jobs/README.md)
modülünü dosya ve grafik seçeneklerinden bağımsız tutuyoruz. Birden çok
üretici aynı kuyruğa yazabilir. Tek işçi kabul sırasını korur. Dizi
başlangıçta ayrılır. Yeni gönderim için yer yoksa gönderici hemen hata
alır. Sınırsız büyüme ve her iş için bir iş parçacığı oluşturma, yoğun
yük altında bellek ve işçi sayısı sınırını kaldırır.

Gönderim ile kapatma aynı kilit altında sıralanır. İşçi geri çağrıyı
kilit dışında çalıştırır. Kapalı ve boş kuyruğu görünce çıkar. Kapatma
ile bellek iadesi ayrıdır. Bu ayrım üreticilerin kapanışı gözleyip kendi
ömürlerini güvenle bitirmesini sağlar. Kuyruk yalnız sahibi tarafından
tüm dış çağrılar bittikten sonra yok edilir.

Linux'ta mevcut POSIX iş parçacığı desteğini kullanıyoruz. CMake kurulu
pakette de Threads hedefini bulur. Windows'ta işletim sisteminin kilit ve
koşul değişkenlerini kullanıyoruz. SDL başlatma, dosya modülü veya ayrı
bir yürütme kütüphanesi gerekmez. Mevcut kaynak yükleyicisinin iptal
ve sonuç toplama sözleşmesi korunur.
