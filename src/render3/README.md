# render3 modülü

3B üçgen ağı (`MtMesh3`, hazır birim küp `mt_mesh3_unit_cube`), yönlü PBR
yüzey gölgeleme (`mt_pbr_shade`), arka yüz budaması ve Z-buffer derinlik
testli 3B çizim hattı (`mt_render3_clear`, `mt_render3_draw_mesh`) sağlar.
RGBA8 çıktısı `MtImage` üzerinden doğrudan Vulkan sunumuyla (`examples/cube3d.c`)
ekrana verilebilir.

- Genel başlık: [`include/mathot/render3.h`](../../include/mathot/render3.h)
- Testler: [`tests/render3.c`](../../tests/render3.c)
- Vulkan 3B demo: [`examples/cube3d.c`](../../examples/cube3d.c)
