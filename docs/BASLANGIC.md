# mathot · Yeni asistan için başlangıç komutu

Aşağıdaki metni mathot klasörü açıkken Gemini 4 Neon (Medium) veya başka
bir kod asistanına gönder. Bu komut geliştirme oturumu içindir.

```text
mathot motorunun geliştirmesini devral. Türkçe çalış. Önce AGENTS.md ve docs/DURUM.md dosyalarını, ardından AGENTS.md içinde belirtilen tüm belgeleri oku. Eski sohbeti varsayma. docs/YOL_HARITASI.md ve docs/EDITOR_PLANI.md içindeki onaylı işler ile uzun vadeli önerileri ayır.

Değişiklik yapmadan git fetch origin çalıştır. Dalı, çalışma ağacını, son commit'leri ve origin/main farkını denetle. bigsidechannel/mathot üzerindeki açık ve kapalı işleri, sıradaki işin yorumlarını, kilometre taşını, önkoşullarını ve son CI sonucunu kontrol et. Erişemediğin kayıtları boş sayma. Kullanıcının değişikliklerini koru.

Bana önce kısaca mevcut sürümü, seçtiğin işi ve bu turdaki kabul ölçütünü söyle. Ardından rutin onay beklemeden tek küçük, doğrulanabilir adımı uygula ve test et. Hâlâ açıksa ve önkoşulları sağlanıyorsa ilk hedef #30, 1.2.0 sprite animasyonu. Önce aynı toplam sürenin farklı kare aralıklarında aynı animasyon karesine ulaştığını sına. İş ilerlemişse güncel kayıttaki ilk eksik ölçütten devam et.

Mimariyi kullanıcı belirler. 1.x C23 kaynak uyumluluğunu koru. API adlarını İngilizce, Doxygen ve belgeleri Türkçe yaz. Oyun kaynaklarını motor deposuna ekleme. Uzun vadeli editör önerilerini uygulama yetkisi sayma.

Her adımda ilgili belgeleri ve docs/DURUM.md dosyasını güncelle. Test kanıtını, doğrulanmayan ortamları ve sıradaki küçük adımı kaydet. Yalnız ilgili dosyaları commit et, origin'e gönder. Ana dalda bash scripts/senkron-kontrol.sh çalıştır ve aynı commit'in GitHub Actions sonucunu ayrıca doğrula. Geçmişi yeniden yazma. Tüm kabul ölçütleri geçmeden işi kapatma. Sürüm kararını docs/SURUMLER.md uyarınca gerekçelendir.

Bağlam azaldığında yeni işe başlama. Yarım kalanları ve varsa eşitleme engelini devir belgesine yaz. Sonunda commit, testler, GitHub durumu ve sonraki adımı bildir. Yeni mimari kararı gerektiğinde seçenekleri ve önerini kullanıcıya sun.
```
