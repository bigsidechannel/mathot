# Alt ajanlarla çalışma

Kullanıcı alt ajan kullanımını istediğinde ana ajan organizatör rolünü
üstlenir ve kullanıcının belirttiği araç, model, fallback ve çalışma
biçimini uygular. Kullanıcı bu yöntemi belirtmediyse mevcut araçları
ve proje kurallarını esas alır. Ana ajan sonuçtan sorumludur.

1. Ana ajan AGENTS.md, zorunlu proje belgeleri ve varsa Mathot skill'lerini
   doğrudan okur. Fetch/status, açık ve kapalı işler, canlı önkoşullar,
   mevcut kabul kanıtları ve kullanıcı kararlarını denetler.
2. Küçük işin hedefini, önkoşulunu, dosya sınırlarını, kabul maddelerini,
   mevcut davranışı, model/araç tercihini ve teslim biçimini belirler.
3. Uygulama işçisine üretim kodunu verir. Test/belge işçisi uygulama
   devrini okuyarak bağımsız kabul senaryolarını ve belge eşliğini kurar.
   Aynı dosyaya eşzamanlı yazılmaması için bağımsız işleri ayırır.
   İşçiler başka ajan, commit/push, yayımlama veya kapsam dışı değişiklik
   başlatmaz; kullanıcı açıkça farklı yetki verirse onu izler.
4. İşçilerin süreç ve çıktısını düzenli kontrol eder. Kullanıcı senkron
   bekleme yöntemini belirtmişse onu kullanır. Model hatasında istenen
   fallback sırasını izler; yarım değişiklikleri korur ve gerçek engeli
   belgeler. Kaynak baskısında seri derleme/test ve düşük öncelik kullanır.
5. Ana ajan diff, test kanıtı, gerçek editör ve gerekiyorsa aynı girdide
   player eşliği, ekran görüntüsü sınırı ve belge kontrolünü inceler.
   Başarısız kabulde nedeni belirler ve hedefli düzeltme görevi verir.
   Kullanıcının bilgisayarı kullanmasını engelleyen yükte ağır süreçleri
   durdurur veya kullanıcı tercihiyle düşük önceliğe alır.
6. Yerel kabulü kaydeder. Commit ve push izni varsa ilgili teslimi
   senkron kontrolü ve aynı commit'in CI sonucu ile doğrular. İş kaydı ancak kabul koşulları tamamlanınca kapanır.
   Mimari değişiklik ve sürüm yayını ilgili kullanıcı kararını izler.
   Son rapor issue, commit, CI, test, görsel, sınır ve sıradaki işi içerir.

## İşçi görevi için şablon

- İş kaydı ve önkoşullar, rol (üretim veya doğrulama/belge).
- İzinli dosyalar ve korunacak API, veri biçimi, İngilizce UI ve tasarım.
- Somut kabul maddeleri, çalıştırılacak testler ve görsel sınırı.
- Kullanıcı tarafından belirtilen araç/model ve fallback sırası.
- Devirde değişen dosyalar, kanıtlar, hata yolları, açık riskler ve çıkış durumu.

Oturumlar arası devir `DURUM.md` ve canlı issue üzerinden yapılır.
