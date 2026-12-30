# audio · Ses efektleri ve müzik

[Genel arayüz](../../include/mathot/audio.h) 48 kHz stereo kullanır.
[miniaudio](../../third_party/README.md) türleri içeride kalır.
[Örnek](../../examples/audio.c) üç kısa tonu aygıtta sırayla oynatır.

```sh
cmake --preset debug -B build-audio -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON
cmake --build build-audio
ctest --test-dir build-audio -R audio.playback -V
./build-audio/mathot_play tests/fixtures --silent
```

`--silent` aygıtta sesi sıfırlar. Duyulabilir örnek için bu seçeneği
kaldır. Çıkış aygıtı olmayan sistemde CTest, MT_AUDIO_OFFLINE ile
doğrudan PCM tamponuna yazar. Çıktı sol ve sağ float örneklerinin
ardışık çiftlerinden oluşur. Etkin kaynak yoksa sessizlik döner.

## Ömür ve hatalar

Kökü, [depoyu](../resources/README.md) ve ses motorunu bu sırayla oluştur.
Ters sırayla kapat. Aşağıdaki örnek geçerli bir MT_ASSET_BYTES sahibi
ve ses motoru bekler.

```c
MtVoice music;
if (mt_audio_play(audio, asset, (MtPlayback){0.5f, true}, &music) == MT_SUCCESS) {
  mt_audio_volume(audio, music, 0.25f);
  /* Oyun ilerledikten sonra yalnızca bu oynatımı durdur. */
  mt_audio_stop(audio, music);
}
```

Sıkıştırılmış dosya bellekte paylaşılır. Her oynatım kendi çözücüsü,
konumu, doğrusal ses düzeyi ve döngü ayarına sahiptir. Başarılı başlatma
depodan yeni sahip alır. Uygulama kendi kimliğini hemen bırakabilir.
Duran sesi `mt_audio_stop`, doğal olarak bitenleri ana döngüde çağrılan
`mt_audio_collect` temizler. Kapanış kalanları bırakır.

Geçersiz kimlik veya [0, 1] dışındaki düzey başka oynatımları etkilemez.
Bozuk içerik başlatılamadığında MT_ERROR_IO alınır.
[Otomatik test](../../tests/audio.c) ses düzeyi, aynı sesin bağımsız iki
oynatımı, döngü, doğal bitiş ve son başvurunun bırakılmasını sınar.

## Veri yolu mikseri, stereo konum ve sahne kapanışı (D8.21–D8.24)

Geriye uyumlu 1.x C23 eklemeleriyle her oynatım bir `MtAudioBus` veri
yoluna atanır ve `ma_pan_mode_balance` ile stereo konumlandırılır:

- `mt_audio_play_bus`: `MtVoiceSpec` (veri yolu, düzey, stereo pan, döngü) ile oynatım başlatır.
- `mt_audio_pan` / `mt_audio_set_spatial`: anlık dengeyi veya mesafe zayıflamalı uzamsal konumu günceller.
- `mt_audio_set_mixer`: `MtAudioBusMixer` solo/susturma ve kanal düzeylerini tüm canlı oynatımlara uygular.
- `mt_audio_stop_bus`, `mt_audio_stop_all`, `mt_audio_voice_count`: veri yolu veya toplu kapatma ile canlı oynatım sayımını yönetir.

`tests/audio.c` (`audio.playback`) aygıtsız PCM determinizmini (`AUDIO_CORE_OK offline_hash=524a81a3e34afa75`), solo susturma eşitliğini (`solo_diff=0.000000`), hareketli stereo konum geçişini (`pan_bal=0.9420`), `MtScenes` geçişi ve kapanışında kaynak bırakmayı (`scene_voices=0 scene_bytes=0`) ve açık `mt_audio_stop_all` temizliğini doğrular. Fiziksel Windows hoparlör ve aygıt değişimi doğrulaması `#96` altında bekler.
