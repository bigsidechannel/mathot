# Mathot 2D ilerleme haritası

[README](../../README.md) · [Katalog](kriterler.tsv) · [Etkileşimli panel](index.html) · [2D hedefleri](../2D_MOTOR_YOL_HARITASI.md)

![Vulkan 1.3 ve C23 ile Mathot 2D hedefleri](progress.svg)

## Haritayı okuma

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

## Bir değişikliği kaydetme

1. [Katalogda](kriterler.tsv) ölçütün kimliğini koru. Sekmeyle ayrılmış
   alanlar sırasıyla kimlik, alan, durum, tarih, kaynak ve kabul koşuludur.
2. Kaynağa GitHub iş numarası veya [dalga paketini](../DALGA_KUYRUGU.md)
   yaz. Paket bağlıysa durum kuyruktan alınır. Kaynağı henüz bulunmayan
   ölçüt için `unknown`, `-` ve `plan` kullan. İnsan gözlemi için `human`
   kullan. Kanıt olmadan `done` verme.
3. Tamamlanma gününü YYYY-AA-GG biçiminde yaz. Açık ölçütlerde tarih
   `-` kalır. [Rapor gününü](tarih.txt) güncelle. Haftalık artış bu gün
   dahil son yedi takvim gününü kapsar. Grafik kapanış tarihlerinden üretilir.
4. Depo kökünde `python3 scripts/progress_atlas.py` ile SVG ve HTML üret.
   Şablon [panel.html.in](panel.html.in) dosyasıdır. Üretilen dosyaları
   elle düzenleme. Colab’da `python3 scripts/progress_atlas.py --check`
   ve `python3 tests/progress_atlas.py` ile doğrula.
5. Kaynakları, iki çıktıyı ve [güncel devri](../DURUM.md) birlikte
   [GitHub’a eşitle](../../AGENTS.md). Önceki tarihli görünümler için
   Git geçmişindeki ilgili commit’in progress.svg dosyasını aç.
