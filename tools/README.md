# Paketleme aracı

[pack.py](pack.py) Python 3.9 veya üstünün standart kütüphanesiyle
bir klasörü [mathot .pak v1](../docs/PAK.md) dosyasına dönüştürür.
Motorun çalışma zamanında Python gerekmez.

Depo kökünde geçerli bir derleme diziniyle

```sh
python3 tools/pack.py tests/fixtures build/media.pak
./build/mathot_media tests/fixtures build/media.pak
```

Çıktı kaynak ağacının dışında, mevcut bir dizinde yeni bir dosya olmalı.
Kaynak altında sembolik bağlantı kullanma. Araç alt dizinlerdeki normal
dosyaları, gizli olanlar dahil, olduğu gibi alır. Yalnız dağıtacağın
dosyaları seç ve paketleme sırasında değiştirme. Zaman damgaları ve
boş klasörler saklanmaz. Geçersiz girdide hata koduyla çıkar.

[Örnek](../examples/media.c) için `MATHOT_GRAPHICS`, `MATHOT_FILES`,
`MATHOT_AUDIO` ve `MATHOT_BUILD_EXAMPLES` açık olmalı. Aynı görsel
iki sahip arasında paylaşılır. İki kökten alınan Vulkan çıktısı ve
aygıtsız FLAC karışımı karşılaştırılır. Otomatik test için
`MATHOT_GPU_TESTS=ON` ile `ctest --test-dir build -R example.media -V`
çalıştır. [Üretici ve okuyucu testi](../tests/package.py) grafik olmadan
`ctest --test-dir build -R filesystem.package -V` ile çalışır.

## İki dilli belge sitesi

`python3 tools/mathot_cli.py package docs-site --out build-docs/site` ile çevrimdışı HTML üretin. Doxygen için önce `python3 tools/mathot_cli.py check api build-api` çalıştırıp site komutuna `--api-dir build-api/html` ekleyin. `index.html` İngilizce, `tr/index.html` Türkçe giriş noktasıdır. Siteyi açmak için sunucu gerekmez.

Yeni rehberi [konu listesinde](docs_catalog.py) her iki dilde aynı anahtarla ve ayrı kaynak yollarıyla tanımlayın. Markdown bağlantılarını belgenin kaynak dizinine göre yazın. Site, eşleşen konuları yerel HTML’ye ve diğer kaynakları GitHub’a bağlar. `python3 tests/test_docs_site.py` eski bağlantıları, dil eşleşmelerini, sayfa içi hedefleri ve indeksleri denetler.

## Mathot LSP ve kural köprüsü

[`mathot_lsp.py`](mathot_lsp.py) yalnızca Python 3.9+ standart kütüphanesiyle stdio üzerinde LSP 3.17 sunucusu sağlar (`.mt2`/`.mtscript`, `.mtscene`, `.input` ve `.rules` için tanılama, tamamlama, tanıma gitme, özet, başvuru, imza yardımı ve belge/çalışma alanı sembolleri):

- `python3 tools/mathot_cli.py lsp [--root <dir>]` stdio JSON-RPC sunucusunu başlatır.
- `python3 tools/mathot_cli.py lsp --check <path> [--root <dir>] [--json]` dosya veya klasör denetler.
- `python3 tools/mathot_cli.py lsp --print-editor-config <vscode|neovim|zed|helix>` hazır düzenleyici yapılandırmasını yazdırır.
- `python3 tools/mathot_cli.py rules to-script <scene.mtscene.rules> [--scene <scene.mtscene>] [--out <file.mt2>]` ([`rules_bridge.py`](rules_bridge.py)) görsel kuralları C23 köprüsüyle uyumlu Script 2.0 kaynağına atomik dönüştürür.

Doğrulama için `python3 tests/test_lsp.py` (`tools.lsp_rules`) çalıştırın.
