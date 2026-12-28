# 002 · Proje sahnesinde son kaydedilen seçim

28 Aralık 2026 · [#161](https://github.com/bigsidechannel/mathot/issues/161)

Editör, her proje sahnesinin yanına `<sahne>.mtscene.selection` yazar.
Birincil seçim ve grup üyeleri kalıcı nesne kimlikleridir. Çizim sırası
değiştiğinde dizi konumu başka bir nesneyi gösterebilir. Bu yüzden sıra
ve seçim ayrı okunur. Sahne v1 biçimi ve genel C23 arayüzü korunur.

## Kayıt

İlk satır `mathot-selection-v1`, ikinci satır birincil kimlik (yoksa 0),
üçüncü satır grup büyüklüğüdür. Ardından seçim sırasıyla her satırda bir
pozitif kimlik bulunur. Sayılar ondalıktır ve her satır LF ile biter.
Tekli seçimde grup büyüklüğü sıfırdır. Boş seçimde iki değer de sıfırdır.

[Kaydetme](../../examples/studio/persistence.c) bu dosyayı sahneyle
birlikte hazırlar ve taşıma hatasında önceki kayda döner. Seçim tek başına
sahneyi değiştirilmiş saydırmaz. Sahne çoğaltıldığında yeni kopyaya o anki
seçim yazılır. Sahne silindiğinde yan dosyası da kaldırılır.
[Dağıtım](../../examples/studio/package.c) dosyayı hem proje kopyasından
hem de doğrudan üretilen `.pak` arşivinden çıkarır. [Komut satırı
paketleyicisi](../../scripts/oyun-paketle.py) Linux ve Windows için aynı
kuralı uygular. `assets` altındaki aynı adlı dosyalar korunur.

## Yeniden açma

Editör geçerli kayıtta silinmiş, gizli veya kilitli nesneleri atlar.
Birincil kimlik kullanılamıyorsa grubun ilk uygun üyesini seçer. Uygun
üye de yoksa seçimi boş bırakır. Eksik dosya, tanınmayan başlık, taşma,
yinelenen grup üyesi, eksik veya fazla veri durumunda grubu kısmen
uygulamaz. Eski açılış davranışına döner ve dolu sahnede ilk nesneyi seçer.

Eski editörler bu isteğe bağlı dosyayı kullanmaz. Sahne verisini
değiştirmeden eski davranışa dönmek için editör kapalıyken yan dosya
proje dışına taşınabilir. [Yeni süreç deneyi](../../scripts/studyo-zorder-hizala.py)
seçimi, hata yollarını ve oyuncudaki çizim sırasını denetler.

Kurtarma kopyası `<sahne>.mtscene.autosave` da yalnız editöre aittir. Oyun
paketine girmez ([#165](https://github.com/bigsidechannel/mathot/issues/165)).
