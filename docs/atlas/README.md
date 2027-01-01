# Mathot ilerleme haritası

[README](../../README.md) · [Hedef ve paket listesi](HEDEFLER.md) · [Etkileşimli panel](index.html) · [Dalga kuyruğu](../DALGA_KUYRUGU.md)

## 2.1 Studio ve motor programı

![Faz bazında doğrulanmış paketler](studio.svg)

`studio.svg`, [D15–D18](../DALGA_KUYRUGU.md) içindeki her iş paketini
yalnız kendi fazında bir kez sayar. Yalnız `[x]` teslimdir. Eski Hub, tür
şablonu ve belge örneklerinin teslim edilmiş olması yeni paketi kapatmaz.
[Karar kaydı](../kararlar/006-profesyonel-studio.md) tasarımı, kuyruk güncel
durumu tutar. Yeni faz eklerken üretici ve regresyon testini birlikte güncelle.

## 2.1 → 3.0+ paket kapsamı

![Alanlara göre teslim edilen işler](future.svg)

[Hedef kataloğundaki](../GELECEK_HEDEFLERI.md) her GH kimliği tanımlandığı anda
paydaya girer. Kuyrukta bu kimliği taşıyan en az bir `[x]` paketi varsa paya
bir eklenir. Örneğin D12.3 ve D13.1 aynı GH-06.06 hedefini bir kez kapsar.
Açık bir ek paket önceki teslimi silmez. Birden fazla bağlantıda panel önce
teslimi, sonra test bekleyen, aktif, engelli veya planlanan durumu gösterir.
Bağlantısı olmayan hedef planlanmış sayılır. Hedefle ilişkilendirilmemiş
çalışmalar paket sekmesinde kalır. Çubukların sağında alan içi oran bulunur.
Genel hesapta her hedef eşit ağırlıktadır. Tam kabul için tanımdaki tüm
koşulları ve ilgili performans bütçelerini ayrıca doğrulamak gerekir.

## Her hedef değişikliğinde

1. Hedefi eklerken, bölerken, birleştirirken veya kapsamını değiştirirken
   aynı değişiklikte kataloğu ve etkilenen paketleri güncelle. Mevcut kimliği
   başka iş için kullanma. Eski teslim yeni kapsamı karşılamıyorsa yeni kimlik aç.
   Alan satırı `### Alan 21 · Uzun alan adı <!-- Kısa ad -->` biçimindedir.
   Çubuk etiketini en fazla 34 karakter tut. Hedef satırını şu biçimde yaz.

   ~~~md
   - **`GH-21.01` · Hedef adı:** Ölçülebilir kabul koşulu.
   ~~~

2. Paket seçildiğinde GH kimliklerini kuyrukta paket adında açıkça belirt.
   Başarı ve hata yolu kanıtlarını yazdıktan sonra `[x]` kullan. 2.0 kabul
   ölçütleri için aşağıdaki ayrı kaydı koru. [Tarihi](tarih.txt) güncelle.
3. `python3 scripts/progress_atlas.py` çalıştır. README'deki `studio.svg`, `future.svg` ve
   `progress.svg`, `HEDEFLER.md` ve `index.html` birlikte üretilir.
   Özetlere elle toplam yazma. Paneli `panel.html.in` üzerinden düzenle.
4. `python3 scripts/progress_atlas.py --check` ve `python3 tests/progress_atlas.py`
   ile doğrula. CI eksik README bağlantısını, yinelenen veya tanımsız kimliği
   ve eski çıktıyı reddeder. Kaynak ve çıktıları aynı commit ile gönder.

## 2.0 kabul ölçütleri

![2.0 kabul ölçütleri](progress.svg)

### Haritayı okuma

Alan numarası ile kutu numarası bir ölçütü belirler. Örneğin **06.05**
Fizik alanındaki katman filtreli ışın sorgusudur. GitHub’da katalogdan
bu kodu bulabilirsin. Ayrıntılar için index.html dosyasını indirip
tarayıcıda aç. Alan veya durum seçip kareye tıklayarak kaynağı incele.

Yeşil kare tamamlandı kaydını, koyu gri eksik kanıtı, mor ise insan
veya fiziksel cihaz gereksinimini gösterir. Kanıtı eksik bir özellik
uygulanmış olabilir. Diğer durumlar kullanıldığında renkleri üstte görünür.

Yüzde, tamamlandı olarak kaydedilen ölçüt sayısının toplam ölçüt sayısına
oranıdır. Her ölçütün ağırlığı eşittir. Aynı hesap her alana ayrı uygulanır.
Bu oran Vulkan ve C23 odaklı 2D yol haritasının kapsamını ölçer.
Başka motorlara göre kalite sıralaması veya kalan çalışma süresi vermez.
Katalog genişlerse oran düşebilir. Geliştirme paketleri ayrıca sayılır.

### Bir değişikliği kaydetme

1. [Katalogda](kriterler.tsv) ölçütün kimliğini koru. Sekmeyle ayrılmış
   alanlar sırasıyla kimlik, alan, durum, tarih, kaynak ve kabul koşuludur.
2. Kaynağa GitHub iş numarası veya [dalga paketini](../DALGA_KUYRUGU.md)
   yaz. Paket bağlıysa durum kuyruktan alınır. Kaynağı henüz bulunmayan
   ölçüt için `unknown`, `-` ve `plan` kullan. İnsan gözlemi için `human`
   kullan. Kanıt olmadan `done` verme.
3. Tamamlanma gününü YYYY-AA-GG biçiminde yaz. Açık ölçütlerde tarih
   `-` kalır. [Rapor gününü](tarih.txt) güncelle. Haftalık artış bu gün
   dahil son yedi takvim gününü kapsar. Grafik kapanış tarihlerinden üretilir.
4. Depo kökünde `python3 scripts/progress_atlas.py` ile tüm çıktıları üret.
   Şablon [panel.html.in](panel.html.in) dosyasıdır. Üretilen dosyaları
   elle düzenleme. Colab’da `python3 scripts/progress_atlas.py --check`
   ve `python3 tests/progress_atlas.py` ile doğrula.
5. Kaynakları, çıktıları ve [güncel devri](../DURUM.md) birlikte
   [GitHub’a eşitle](../../AGENTS.md). Önceki tarihli görünümler için
   Git geçmişindeki ilgili commit’in progress.svg dosyasını aç.
