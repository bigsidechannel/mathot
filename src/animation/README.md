# animation · Sprite animasyon zamanlaması

[Genel arayüz](../../include/mathot/animation.h) tek seferlik (`MT_ANIM_ONCE`)
ve döngüsel (`MT_ANIM_LOOP`) sprite animasyonlarının kare zamanlamasını ve
durum geçişlerini yönetir. Bellek tahsisi, SDL veya GPU gerektirmez.

Zaman birimi nanosaniyedir (`uint64_t`). Bu sayede kayan nokta yuvarlama
hatası oluşmaz ve aynı toplam süre farklı kare aralıklarına bölündüğünde
aynı kare dizini ile kare içi zamana ulaşılır. Klibin `frames` dizisinin
sahipliği çağıran taraftadır; her karenin süresi sıfırdan büyük ve toplam
klip süresi `uint64_t` aralığında olmalıdır.

```c
static const MtAnimFrame frames[] = {
    {.frame_index = 0, .duration_ns = 100000000ULL},
    {.frame_index = 1, .duration_ns = 50000000ULL},
};
const MtAnimClip clip = {
    .frames = frames, .frame_count = 2, .mode = MT_ANIM_LOOP};
MtAnimState state;
uint32_t frame = 0;
if (mt_anim_init(clip, &state) == MT_SUCCESS &&
    mt_anim_step(clip, &state, 120000000ULL) == MT_SUCCESS &&
    mt_anim_current_frame(clip, &state, &frame) == MT_SUCCESS) {
  /* frame == 1, state.frame_elapsed_ns == 20000000 */
}
```

## Durum geçişleri ve hatalar

- `mt_anim_pause` mevcut kareyi ve zamanı koruyarak oynatmayı durdurur.
- `mt_anim_resume` tamamlanmamış klibi kaldığı yerden sürdürür. Tamamlanmış
  tek seferlik klip yalnızca `mt_anim_restart` ile yeniden başlar.
- Geçersiz klip, sıfır kare süresi, toplam süre taşması, NULL işaretçi veya
  klibe uyumsuz durum `MT_ERROR_INVALID_ARGUMENT` döndürür ve mevcut durumu
  değiştirmez.

## Testler

[CTest](../../tests/animation.c) için `ctest --test-dir build-debug -R animation
--output-on-failure` çalıştır. Tek seferlik ve döngüsel kiplerde farklı kare
aralıklarının eşitliğini, duraklatma/devam/yeniden başlatma geçişlerini ve
geçersiz girdi sınırlarını doğrular.
