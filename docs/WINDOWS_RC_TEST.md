# Mathot 2.0 RC · Windows Fiziksel Donanım ve Son Kabul Kılavuzu (`#96`)

Bu kılavuz, kod tarafı %100 tamamlanan Mathot 2.0 RC sürümünde kalan son **7 fiziksel donanım / insan kabul kriterini** (`08.07`, `08.08`, `09.07`, `12.09`, `12.10`, `13.09`, `13.10`) tek bir Windows oturumunda doğrulamak için hazırlanmıştır.

## 1. İndirilecek Paketler (GitHub Actions)

GitHub deposundaki **Actions → `Windows x64 Vulkan test paketi`** son başarılı koşusundan şu iki arşivi indirip boş bir klasöre açın:

1. `mathot-windows-gpu.zip` (fiziksel Vulkan GPU + 2D ışık shader + bellek ayırıcı doğrulama paketi)
2. `mathot-windows-studio.zip` (`mathot-editor.exe`, `mathot-player.exe`, fikstürler ve `studyo-windows.cmd`)

## 2. Adım Adım Test Akışı (~15–20 dk)

### A. Fiziksel Windows GPU Doğrulaması (`13.09`)
1. `mathot-windows-gpu` klasöründe `gpu-test.cmd` dosyasını çalıştırın.
2. Oluşan `gpu-result.txt` dosyasında:
   - Gerçek GPU adının (`NVIDIA`, `AMD` veya `Intel`, `llvmpipe` değil) göründüğünü,
   - Tüm GPU testlerinin hatasız geçtiğini doğrulayın.
3. `gpu-result.txt` dosyasını saklayın.

### B. Fiziksel Windows Hoparlörü ve Canlı Ses Aygıtı Değişimi (`08.07`, `08.08`)
1. `mathot-windows-studio` klasöründe `mathot-editor.exe` uygulamasını açın.
2. Bir ses dosyası (`.wav`) ekleyip **Play** kipinde sesi fiziksel hoparlörden/kulaklıktan duyduğunuzu doğrulayın (`08.07`).
3. Oyun çalışırken Windows ses çıkışını başka bir aygıta (ör. hoparlör ↔ kulaklık) geçirin; sesin çökmeden yeni aygıttan devam ettiğini doğrulayın (`08.08`).

### C. Fiziksel Oyun Kumandası ile Menü (`09.07`)
1. Windows makineye fiziksel bir oyun kumandası (Xbox / DualSense / XInput) bağlayın.
2. `mathot-player.exe` içinde yalnızca kumanda yön/onay tuşlarıyla menüde gezinip oyunu başlatın (`09.07`).

### D. İlk Kullanıcı İki Sahneli Oyun Akışı ve Taşınan Paket (`12.09`, `12.10`, `13.10`)
1. Projeyi daha önce kullanmamış bir katılımcı (veya temiz akış gözlemi):
   - Kendi PNG görseli ve WAV sesiyle 2 sahneli küçük bir oyun oluşturur (`12.09`).
   - İlk takıldığı/tereddüt ettiği adımı not alır (`12.10`).
   - Oyunu dışa aktarıp oluşan paketi farklı bir klasörde veya ikinci bir bilgisayarda `mathot-player.exe` ile çalıştırır (`13.10`).

## 3. Geri Gönderilecek Kanıtlar

Test sonrası şu 3 çıktıyı paylaşmanız yeterlidir; bulgular yamalandıktan sonra `2.0.0` etiketi çıkarılır:

1. `gpu-result.txt` (ve varsa `studyo-windows.cmd` çıktısı)
2. 7 kriter için kısa `OK / HATA` notu (varsa ekran görüntüsü veya hata mesajı)
3. `12.10` ilk takılan adım notu
