# Mathot Release & Pages Kontrol Listesi

## Doğrulama Komutları
```bash
python3 scripts/lisans-kontrol.py --repo
python3 scripts/belge-kontrol.py
python3 scripts/progress_atlas.py --check
python3 -m unittest tests/test_docs_site.py tests/test_docs_examples.py
```

## Paketleme & Pages Dosyaları
- Linux / Windows paketleme: `scripts/paketle-uygulamalar.sh`, `scripts/paketle-windows-editor.py`
- Tek İngilizce Pages akışı: `tools/build_docs_site.py`, `tools/docs_catalog.py`, `.github/workflows/docs-pages.yml`
- Eski sürümlere dokunma; yayın adayı kanıtlarını 3 temiz sistemde topla ve yayın öncesi kullanıcı onayı al.
