# audio_dsp modülü

3B/2D mesafe zayıflama ve sabit güç stereo panning (`mt_audio_spatial_gains`),
mikser veri yolu kazanç hesaplama (`mt_audio_mixer_gain`) ve tek kutuplu alçak
geçiren DSP filtresi (`mt_dsp_lowpass_init`, `mt_dsp_lowpass_apply`)
işlevlerini sağlar.

- Genel başlık: [`include/mathot/audio_dsp.h`](../../include/mathot/audio_dsp.h)
- Testler: [`tests/product.c`](../../tests/product.c)

## Solo ve susturma destekli çoklu veri yolu mikseri (D8.22)

`MT_AUDIO_BUS_COUNT` (3), `MtAudioBusState`, `MtAudioBusMixer`,
`mt_audio_bus_mixer_default` ve `mt_audio_bus_mixer_gain` herhangi bir
kanalda solo etkinken diğer kanalları sıfırlar, susturmayı ve ana kapatmayı
uygular, sonlu olmayan düzeylerde `*out_gain` çıktısını koruyarak
`MT_ERROR_INVALID_ARGUMENT` döndürür. `tests/product.c` solo matrisini ve
hareketli kaynak stereo denge/mesafe zayıflama taramasını doğrular.
