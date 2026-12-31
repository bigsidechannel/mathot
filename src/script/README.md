# script · Gömülü C23 baytkod VM (v1 ve kayıt tabanlı v2) ve canlı yenileme

[Genel arayüz](../../include/mathot/script_vm.h) iki geriye uyumlu katman sağlar:

- **VM 1.0 (`mt_vm_*`, `mt_script_*`, `mt_hotreload_check`):** Sabit adım limitli, harici bağımlılıksız yığın tabanlı baytkod sanal makinesi, basit betik derleyicisi ve FNV-1a içerik özetiyle canlı yenileme algılayıcısı.
- **VM 2.0 (`mt_vm2_*`, `mt_script2_*` — `GH-06.01`, `GH-06.02`, `GH-06.09`):**
  - Sıfır yığın tahsisli, 32-bit sabit genişlikli kayıt tabanlı komut kümesi (`ABC`/`ABx`) ve statik tipli Mathot Script 2.0 derleyicisi (`int`, `bool`, ondalık mikro-`fixed`, `enum`, değer açılımlı `struct`, sabit kapasiteli `array<T, N>`, özyinelemeli `fn`).
  - Kaydedilebilir ve rollback uyumlu korutin ilkelleri (`yield`, `wait_frames(n)`, `wait_seconds(t)`, `await_event("name")`), kare hızından bağımsız deterministik artık süre devri ve sağlama toplamlı little-endian anlık görüntü (`mt_vm2_snapshot_save`/`load`, `mt_vm2_state_hash`).
  - Deterministik kum havuzu kotaları (`max_steps_per_resume`, `max_total_steps`, `max_call_depth`, `max_host_calls`, `max_arrays`, `max_array_cells`) ve dosya/ağ/süreç erişimini varsayılan olarak reddeden yetenek maskeleri (`MT_VM2_CAP_*`).
  - Hata ayıklayıcı üstverisi (`code_lines`, `funcs`, `locals`) ile kesme noktası, `Step Over`/`Into`/`Out`, canlı çağrı yığını ve yerel değişken izleme (`mt_vm2_pc_line`, `mt_vm2_debug_step`, `mt_vm2_debug_stack`, `mt_vm2_debug_locals`).
  - İsimli işlev çağrısı (`GH-06.08`): `MtVm2FuncInfo` (`param_types[8]`, `return_type`), `MtVm2CallSpec`, `mt_script2_find_func` ve `mt_vm2_call` ile kök dönüş çerçevesi `mt_vm2_debug_stack` dışında tutularak derlenmiş Mathot Script 2.0 işlevleri doğrudan çağrılabilir.
