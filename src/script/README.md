# script · Gömülü C23 baytkod VM (v1 ve kayıt tabanlı v2) ve canlı yenileme

[Genel arayüz](../../include/mathot/script_vm.h) iki geriye uyumlu katman sağlar:

- **VM 1.0 (`mt_vm_*`, `mt_script_*`, `mt_hotreload_check`):** Sabit adım limitli, harici bağımlılıksız yığın tabanlı baytkod sanal makinesi, basit betik derleyicisi ve FNV-1a içerik özetiyle canlı yenileme algılayıcısı.
- **VM 2.0 (`mt_vm2_*`, `mt_script2_*` — `GH-06.01`, `GH-06.02`, `GH-06.09`):**
  - Sıfır yığın tahsisli, 32-bit sabit genişlikli kayıt tabanlı komut kümesi (`ABC`/`ABx`) ve statik tipli Mathot Script 2.0 derleyicisi (`int`, `bool`, ondalık mikro-`fixed`, `enum`, değer açılımlı `struct`, sabit kapasiteli `array<T, N>`, özyinelemeli `fn`).
  - Kaydedilebilir ve rollback uyumlu korutin ilkelleri (`yield`, `wait_frames(n)`, `wait_seconds(t)`, `await_event("name")`), kare hızından bağımsız deterministik artık süre devri ve sağlama toplamlı little-endian anlık görüntü (`mt_vm2_snapshot_save`/`load`, `mt_vm2_state_hash`).
  - Deterministik kum havuzu kotaları (`max_steps_per_resume`, `max_total_steps`, `max_call_depth`, `max_host_calls`, `max_arrays`, `max_array_cells`) ve dosya/ağ/süreç erişimini varsayılan olarak reddeden yetenek maskeleri (`MT_VM2_CAP_*`).
  - Hata ayıklayıcı üstverisi (`code_lines`, `funcs`, `locals`) ile kesme noktası, `Step Over`/`Into`/`Out`, canlı çağrı yığını ve yerel değişken izleme (`mt_vm2_pc_line`, `mt_vm2_debug_step`, `mt_vm2_debug_stack`, `mt_vm2_debug_locals`).
  - İsimli işlev çağrısı (`GH-06.08`): `MtVm2FuncInfo` (`param_types[8]`, `return_type`), `MtVm2CallSpec`, `mt_script2_find_func` ve `mt_vm2_call` ile kök dönüş çerçevesi `mt_vm2_debug_stack` dışında tutularak derlenmiş Mathot Script 2.0 işlevleri doğrudan çağrılabilir.

## Script 2.0 kaynaklarını C23 olarak bağlama (D12.3)

Depo kökünde yerel derleyiciyi oluştur. `mtscript` dosya uzantısından bağımsız
olarak Script 2.0 sözdizimi bekler. Girdi sınırı 1 MiB'dir.

```sh
cmake --preset release -DMATHOT_GRAPHICS=OFF
cmake --build build-release -j1 --target mtscript
build-release/mtscript tests/aot/parity.mt2 parity > build-release/parity.c
```

CMake ile Mathot kaynak ağacını kullanan bir hedefe her betiği ayrı adla ekle.
Derleme, kaynak değiştiğinde C23 dosyasını yeniden üretir.

```cmake
mathot_aot(my_game parity scripts/parity.mt2)
mathot_aot(my_game scoring scripts/score.mtscript RULES)
```

`RULES` (komut satırında `--rules`) 16 standart kural imzasını etkinleştirir.
Çalışma zamanında aynı sıradaki gerçek geri çağrıları `MtVm2Context` ile ver.
Özel host imzaları için komut satırı seçeneği yoktur. Ad ASCII harfle başlar,
en fazla 48 harf, rakam veya alt çizgiden oluşur. Çapraz derlemelerde aynı
kaynaktan ana makine için üretilen aracın mutlak yolunu
`-DMATHOT_MTSCRIPT_HOST=/path/to/mtscript` ile belirt.

```c
#include "script2_aot.h"
extern const MtScriptAot mt_aot_script_parity;

MtResult start_script(MtVm2State *vm) {
  MtResult r = mt_vm2_init(vm, mt_aot_script_parity.program, mt_vm2_sandbox_default());
  if (r != MT_SUCCESS)
    return r;
  return mt_aot_resume(&mt_aot_script_parity, vm, NULL);
}
```

İsimli çağrılar için `mt_aot_call`, beklemeler için `mt_aot_tick` ve
`mt_aot_signal` kullan. [Eşlik testi](../../tests/script_aot.c) anlık
görüntü aktarımını ve hata durumlarını gösterir. Üretilen C kodu doğrulanmış
komutları sabit işlenenlerle doğrudan çağırır. Giriş ve işlev dönüşlerinde
program sayacı kullanılır. Baytkod, hata ayıklama ve kayıt uyumu için korunur.
Bu yol aynı sürümün özel başlıklarına bağlıdır.

## Studio ve Player için oyun dizini (D13.1)

`MATHOT_GAME_SCRIPTS` seçeneğine yalnızca oyuna dağıtılacak Script 2.0
kaynaklarının bulunduğu dizini ver. CMake, alt dizinlerdeki `.mt2` ve
`.mtscript` dosyalarını kural imzalarıyla derler. Her iki uygulama da aynı
tabloyu kullanır. Özel CMake hedefinde `mathot_aot_directory(my_game dizin)`
aynı tabloyu üretir. Hedef başına bir dizin kullanılabilir.

```sh
cmake --preset release -B build-game -DMATHOT_GRAPHICS=ON \
  -DMATHOT_GAME_SCRIPTS="$PWD/tests/aot/game"
cmake --build build-game -j1 --target mathot_player mathot_editor_app
```

Kural çağrısında dosyanın tamamı gömülü kaynakla birebir eşleşirse doğrudan
derlenmiş işlev çalışır. Dosya değişirse yorumlayıcı yeni içeriği doğrular.
Hatalı kaynak eski koda geri dönmez. Eksik dosya hatadır. Kaynak dosyalarını
oyun paketinde tut. Satır sonu değişiklikleri de eşleşmeyi bozar.
`MATHOT_AOT_TRACE=1` ile SDL günlüğünde `script_aot` satırlarını izle.

Bu seçenek **kaynak metnini iki çalıştırılabilir dosyaya da gömer**.
Paylaşılmayacak betikleri bu dizine koyma. Boş dizin, geçersiz kaynak ve
sembolik bağlantılı betik kabul edilmez. Kural çalışma zamanı dosya başına
256 KiB sınırını korur. Seçeneğin varsayılanı boştur. Önceki yapılandırmayı
kapatmak için aynı dizini `-DMATHOT_GAME_SCRIPTS=` ile yeniden yapılandır.
