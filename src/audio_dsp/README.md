# audio_dsp modülü

3B/2D mesafe zayıflama ve sabit güç stereo panning (`mt_audio_spatial_gains`),
mikser veri yolu kazanç hesaplama (`mt_audio_mixer_gain`) ve tek kutuplu alçak
geçiren DSP filtresi (`mt_dsp_lowpass_init`, `mt_dsp_lowpass_apply`)
işlevlerini sağlar.

- Genel başlık: [`include/mathot/audio_dsp.h`](../../include/mathot/audio_dsp.h)
- Testler: [`tests/product.c`](../../tests/product.c)
