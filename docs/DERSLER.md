# Mathot Mühendislik Dersleri

1.x dönemine ait ayrıntılı kök neden kayıtları
[`docs/archive/SUMMARY_1X.md`](archive/SUMMARY_1X.md) içine arşivlenmiştir.

## Aktif Kurallar (2.0.0)

1. **Tek kaynak ilkesi:** `mathot_sdk2d.h` yalnızca `assets/editor/mathot_sdk2d.h`
   altında tutulur; kopya başlık oluşturulmaz.
2. **Hedef sınırları:** `mathot_studio_runtime` ve `mathot-player` asla
   editör UI dosyalarına bağlanmaz (`tools/mathot_cli.py check quality` ile
   otomatik denetlenir).
3. **Renk belirteçleri:** Panel dosyalarında (`PANELS`) ham hex renk
   sabiti kullanılmaz; tüm renkler `theme.c` belirteçlerinden gelir.
4. **Saf 2D kapsamı:** 3B modülleri 2.0.0 ile kaldırılmıştır; yeni modüller
   yalnızca 2D oyun üretimini hedefler.
5. **Colab doğrulaması:** Derleme ve testler yalnızca Google Colab ve GitHub
   Actions üzerinde doğrulanır; yerelde uygulama açılmaz.
6. **Biçim denetimi** · D10.2 ve D10.3 başlıklarında uzun Doxygen
   yorumları ile çok satırlı bayrak maskeleri Clang 18 ve 23'te farklı
   hizalandı. Değişen dosyaların denetimi eski bir başlıktaki hatayı
   atlayabilir. Göndermeden önce Colab'da CI ile aynı sürümü ve aşağıdaki
   kapsamı kullan. Yeni dosyaların da listede olduğundan emin ol.

   ```bash
   git ls-files -z --cached --others --exclude-standard -- '*.c' '*.h' |
     xargs -0 -r clang-format-18 --dry-run --Werror
   ```
