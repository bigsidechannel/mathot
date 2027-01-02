#ifndef MATHOT_STUDIO_ENGINE_SYSTEMS_H
#define MATHOT_STUDIO_ENGINE_SYSTEMS_H

#include "mathot_sdk2d.h"
#include <mathot/editor.h>
#include <mathot/mathot.h>
#include <mathot/world2d.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* =========================================================================
 * Stage 9: Input Actions & Gamepad Mapping (.input, mathot-input-v1)
 * ========================================================================= */

typedef enum {
  STUDIO_GPAXIS_NONE = -1,
  STUDIO_GPAXIS_LX_NEG = 0,
  STUDIO_GPAXIS_LX_POS = 1,
  STUDIO_GPAXIS_LY_NEG = 2,
  STUDIO_GPAXIS_LY_POS = 3,
  STUDIO_GPAXIS_LT = 4,
  STUDIO_GPAXIS_RT = 5,
  STUDIO_GPAXIS_COUNT = 6
} StudioGamepadAxisBind;

typedef struct {
  char name[32];
  uint32_t key_primary;
  uint32_t key_secondary;
  int gamepad_button; /* MtGamepadButton or -1 */
  int gamepad_axis;   /* StudioGamepadAxisBind or -1 */
  float deadzone;     /* [0.0f, 0.95f] */
  bool held;
  bool prev_held;
  bool pressed;
  bool released;
  float value;
  bool key_down;
  bool key_prim_down;
  bool key_sec_down;
  bool gp_btn_down;
  float gp_axis_val;
} StudioInputAction;

/** @brief 2D eksen sorgusu için eylem adı dörtlüsü. */
typedef struct {
  const char *neg_x;
  const char *pos_x;
  const char *neg_y;
  const char *pos_y;
} StudioInputAxisSpec;

typedef struct {
  StudioInputAction *items;
  int count;
  int capacity;
  MtInput *mt_input;
} StudioInputMap;

void studio_input_map_init(StudioInputMap *m);
void studio_input_map_defaults(StudioInputMap *m);
void studio_input_map_clear(StudioInputMap *m);
void studio_input_map_free(StudioInputMap *m);
bool studio_input_map_copy(StudioInputMap *dst, const StudioInputMap *src);
void studio_input_map_move(StudioInputMap *dst, StudioInputMap *src);
int studio_input_map_find(const StudioInputMap *m, const char *name);
int studio_input_map_add(StudioInputMap *m, const char *name,
                         uint32_t key_primary, uint32_t key_secondary,
                         int gamepad_button, int gamepad_axis, float deadzone);
bool studio_input_map_remove(StudioInputMap *m, int index);
bool studio_input_map_rebind_key(StudioInputMap *m, int index, uint32_t key,
                                 bool secondary);
bool studio_input_map_rebind_gamepad(StudioInputMap *m, int index, int button,
                                     int axis, float deadzone);
void studio_input_map_begin_frame(StudioInputMap *m);
void studio_input_map_apply_key(StudioInputMap *m, uint32_t scancode,
                                bool down);
void studio_input_map_apply_gamepad_button(StudioInputMap *m, int button,
                                           bool down);
void studio_input_map_apply_gamepad_axis(StudioInputMap *m, int sdl_axis,
                                         float raw_value);
void studio_input_map_release_gamepad(StudioInputMap *m);
void studio_input_map_reset_runtime(StudioInputMap *m);
bool studio_input_map_held(const StudioInputMap *m, const char *name);
bool studio_input_map_pressed(const StudioInputMap *m, const char *name);
bool studio_input_map_released(const StudioInputMap *m, const char *name);
float studio_input_map_value(const StudioInputMap *m, const char *name);
MtVec2 studio_input_map_axis2d(const StudioInputMap *m, const char *neg_x,
                               const char *pos_x, const char *neg_y,
                               const char *pos_y);
/** @brief Yalnız atanmış eylem tuşları ve klavye durumundan 2D eksen üretir. */
MtVec2 studio_input_map_axis2d_kb(const StudioInputMap *m, const bool *kb_state,
                                  int kb_count, StudioInputAxisSpec spec);
bool studio_input_map_sync_mt_input(StudioInputMap *m, uint64_t interval_ns);
bool studio_input_map_is_default(const StudioInputMap *m);
uint64_t studio_input_map_hash(const StudioInputMap *m, uint64_t seed);
bool studio_input_map_write_fp(const StudioInputMap *m, FILE *fp);
bool studio_input_map_save(const StudioInputMap *m, const char *scene_path);
int studio_input_map_load(StudioInputMap *m, const char *scene_path);

/* =========================================================================
 * Stage 10: In-Game UI / HUD & Anchor Layout (.ui, mathot-ui-v1)
 * ========================================================================= */

typedef enum {
  STUDIO_UI_PANEL = 0,
  STUDIO_UI_LABEL = 1,
  STUDIO_UI_BUTTON = 2,
  STUDIO_UI_PROGRESS = 3,
  STUDIO_UI_IMAGE = 4,
  STUDIO_UI_CONTAINER_H = 5,
  STUDIO_UI_CONTAINER_V = 6,
  STUDIO_UI_KIND_COUNT = 7
} StudioUiWidgetKind;

typedef enum {
  STUDIO_ANCHOR_TOP_LEFT = 0,
  STUDIO_ANCHOR_TOP_CENTER = 1,
  STUDIO_ANCHOR_TOP_RIGHT = 2,
  STUDIO_ANCHOR_CENTER_LEFT = 3,
  STUDIO_ANCHOR_CENTER = 4,
  STUDIO_ANCHOR_CENTER_RIGHT = 5,
  STUDIO_ANCHOR_BOTTOM_LEFT = 6,
  STUDIO_ANCHOR_BOTTOM_CENTER = 7,
  STUDIO_ANCHOR_BOTTOM_RIGHT = 8,
  STUDIO_ANCHOR_STRETCH = 9,
  STUDIO_ANCHOR_COUNT = 10
} StudioUiAnchor;

typedef struct {
  uint32_t id;
  uint32_t parent_id;
  StudioUiWidgetKind kind;
  StudioUiAnchor anchor;
  float x;
  float y;
  float w;
  float h;
  float value;
  float min_value;
  float max_value;
  uint32_t bg_hex;
  uint32_t fg_hex;
  bool visible;
  bool focusable;
  char name[32];
  char text[96];
  char action[32];
  MtRect computed;
} StudioUiWidget;

typedef struct {
  StudioUiWidget *items;
  int count;
  int capacity;
  uint32_t next_id;
  uint32_t focused_id;
  /** @brief Metin olcegi carpani ([0.75, 2.0], varsayilan 1.0). */
  float text_scale;
  /** @brief Oyun ici UI yerellestirme tablosu (MtI18n). */
  MtI18n i18n;
  /** @brief Allocation-free data-driven HUD variable bindings (UI v2). */
  MtHudBindBank bindings;
  /** @brief Source format version loaded from disk (1 or 2). */
  uint32_t format_version;
} StudioGameUiBank;

void studio_game_ui_init(StudioGameUiBank *b);
void studio_game_ui_clear(StudioGameUiBank *b);
void studio_game_ui_free(StudioGameUiBank *b);
bool studio_game_ui_copy(StudioGameUiBank *dst, const StudioGameUiBank *src);
void studio_game_ui_move(StudioGameUiBank *dst, StudioGameUiBank *src);
int studio_game_ui_find(const StudioGameUiBank *b, uint32_t id);
uint32_t studio_game_ui_add(StudioGameUiBank *b, StudioUiWidget w);
bool studio_game_ui_remove(StudioGameUiBank *b, uint32_t id);
void studio_game_ui_solve_layout(StudioGameUiBank *b, float vw, float vh);
/** @brief En az bir görünür ve odaklanabilir oyun UI öğesi varsa true döner. */
bool studio_game_ui_has_focusable(const StudioGameUiBank *b);
/** @brief Görünüm dışına taşan veya çakışan görünür UI öğe sayısını döndürür.
 */
int studio_game_ui_check_layout_overflow(const StudioGameUiBank *b, float vw,
                                         float vh);
uint32_t studio_game_ui_focus_step(StudioGameUiBank *b, int delta);
const char *studio_game_ui_activate_focused(const StudioGameUiBank *b);
uint32_t studio_game_ui_hit_test(const StudioGameUiBank *b, MtRect viewport,
                                 MtVec2 mouse_px);
const char *studio_ui_anchor_name(StudioUiAnchor anchor);
/** @brief '@' ile baslayan metinleri MtI18n uzerinden etkin dilde cozer. */
const char *studio_game_ui_resolve_text(const StudioGameUiBank *b,
                                        const char *raw_text);
/** @brief Oyun UI etkin dil kodunu degistirir (or. "en", "tr"). */
bool studio_game_ui_set_locale(StudioGameUiBank *b, const char *locale);
/** @brief Oyun UI yerellestirme tablosuna ceviri ekler veya gunceller. */
bool studio_game_ui_set_loc(StudioGameUiBank *b, const char *locale,
                            const char *key, const char *value);
/** @brief Evaluates all UI v2 (and in-memory v1 bind:) HUD bindings against
 * vars and updates widget text, bar range/value, and visibility in place. */
size_t studio_game_ui_eval_bindings(StudioGameUiBank *b,
                                    const MtVarStore *vars);
uint64_t studio_game_ui_hash(const StudioGameUiBank *b, uint64_t seed);
bool studio_game_ui_write_fp(const StudioGameUiBank *b, FILE *fp);
bool studio_game_ui_save(const StudioGameUiBank *b, const char *scene_path);
int studio_game_ui_load(StudioGameUiBank *b, const char *scene_path);

/* =========================================================================
 * Stage 11: 2D Audio Bus Mixer & Event Cues (.audio, mathot-audio-v1)
 * ========================================================================= */

typedef enum {
  STUDIO_BUS_MASTER = 0,
  STUDIO_BUS_MUSIC = 1,
  STUDIO_BUS_SFX = 2,
  STUDIO_BUS_UI = 3,
  STUDIO_BUS_COUNT = 4
} StudioAudioBusId;

typedef struct {
  float volume;
  bool muted;
  bool solo;
  float fade_target;
  float fade_rate; /* volume units per second; 0 = inactive */
} StudioAudioBus;

typedef struct {
  char event_name[32];
  char asset_path[128];
  StudioAudioBusId bus;
  float volume;
  float pitch;
  float spatial_radius; /* 0 = 2D non-spatial */
  bool loop;
} StudioAudioCue;

typedef struct {
  float left;
  float right;
} StudioStereoGain;

/** @brief Aygitsiz stereo PCM karisim istatistikleri ve FNV-1a ozeti. */
typedef struct {
  float rms_left;
  float rms_right;
  float balance;
  float max_abs;
  uint64_t sample_hash;
  int frames;
} StudioAudioMixStats;

typedef struct {
  StudioAudioBus buses[STUDIO_BUS_COUNT];
  StudioAudioCue *cues;
  int cue_count;
  int cue_capacity;
  MtVec2 listener_pos;
  /** @brief SFX veya UI aktifken muzik veriyolunu otomatik kis (ducking). */
  bool duck_music;
  /** @brief Anlik veriyolu seviye gostergesi (kalici degil). */
  float bus_activity[STUDIO_BUS_COUNT];
  /** @brief Son tetiklenen ses olayinin stereo kazanci (kalici degil). */
  StudioStereoGain last_stereo;
  /** @brief Gecerli ses olay tetik sayaci (sessiz aygitta da artar). */
  uint32_t cues_triggered;
} StudioAudioMixer;

void studio_audio_mixer_init(StudioAudioMixer *mx);
void studio_audio_mixer_clear(StudioAudioMixer *mx);
void studio_audio_mixer_free(StudioAudioMixer *mx);
bool studio_audio_mixer_copy(StudioAudioMixer *dst,
                             const StudioAudioMixer *src);
void studio_audio_mixer_move(StudioAudioMixer *dst, StudioAudioMixer *src);
void studio_audio_mixer_fade_bus(StudioAudioMixer *mx, StudioAudioBusId bus,
                                 float target_vol, float duration_sec);
void studio_audio_mixer_step(StudioAudioMixer *mx, float dt);
float studio_audio_mixer_bus_gain(const StudioAudioMixer *mx,
                                  StudioAudioBusId bus);
StudioStereoGain studio_audio_mixer_spatial_gain(const StudioAudioMixer *mx,
                                                 StudioAudioBusId bus,
                                                 float base_vol,
                                                 MtVec2 emitter_pos,
                                                 float max_radius);
void studio_audio_mix_add_stereo(float *dst_stereo, const float *src_stereo,
                                 int frames, StudioStereoGain gain);
void studio_audio_mix_stats(const float *stereo, int frames,
                            StudioAudioMixStats *out);
int studio_audio_mixer_find_cue(const StudioAudioMixer *mx,
                                const char *event_name);
int studio_audio_mixer_set_cue(StudioAudioMixer *mx, StudioAudioCue cue);
bool studio_audio_mixer_remove_cue(StudioAudioMixer *mx,
                                   const char *event_name);
bool studio_audio_mixer_is_default(const StudioAudioMixer *mx);
uint64_t studio_audio_mixer_hash(const StudioAudioMixer *mx, uint64_t seed);
bool studio_audio_mixer_write_fp(const StudioAudioMixer *mx, FILE *fp);
bool studio_audio_mixer_save(const StudioAudioMixer *mx,
                             const char *scene_path);
int studio_audio_mixer_load(StudioAudioMixer *mx, const char *scene_path);

/* =========================================================================
 * Stage 12: Advanced 2D Camera, Pixel-Perfect & Parallax (.camera)
 * ========================================================================= */

enum { STUDIO_PARALLAX_MAX = 8 };

typedef struct {
  char name[32];
  char asset_path[128];
  float scroll_x;
  float scroll_y;
  bool repeat_x;
  bool repeat_y;
  int z_order;
  /* 0.0f means default 1.0f for zero-initialized callers; range (0, 1]. */
  float opacity;
} StudioParallaxLayer;

enum { STUDIO_CAM_ZONE_MAX = 16 };

/** @brief Adlandırılmış Metroidvania kamera bölgesi. */
typedef struct {
  char name[32];
  MtCameraZone2 zone;
} StudioCameraZone;

typedef struct {
  MtVec2 pos;
  float zoom;
  uint32_t follow_node_id;
  float damping;
  MtVec2 deadzone;
  bool use_bounds;
  float min_x, min_y, max_x, max_y;
  bool pixel_perfect;
  int base_width;
  int base_height;
  float shake_trauma;
  float shake_decay;
  float shake_max_offset;
  uint32_t shake_seed;
  MtVec2 shake_offset;
  StudioParallaxLayer parallax[STUDIO_PARALLAX_MAX];
  int parallax_count;
  StudioCameraZone zones[STUDIO_CAM_ZONE_MAX];
  int zone_count;
  MtCameraZoneRig2 zone_rig;
  bool zone_rig_initialized;
} StudioCamera2D;

void studio_camera2d_init(StudioCamera2D *c);
void studio_camera2d_add_trauma(StudioCamera2D *c, float amount);
void studio_camera2d_step(StudioCamera2D *c, MtVec2 target_pos, bool has_target,
                          float dt);
int studio_camera2d_integer_scale(int view_w, int view_h, int base_w,
                                  int base_h);
MtVec2 studio_camera2d_render_pos(const StudioCamera2D *c,
                                  float pixels_per_unit);
MtVec2 studio_camera2d_parallax_offset(const StudioCamera2D *c, int layer_idx);
int studio_camera2d_add_parallax(StudioCamera2D *c, StudioParallaxLayer layer);

/** @brief Bölgeyi sonuna ekler ve dizinini verir, geçersizse -1. */
int studio_camera2d_add_zone(StudioCamera2D *c, StudioCameraZone zone);

/** @brief Tüm bölgeleri ve takip durumunu temizler. */
void studio_camera2d_clear_zones(StudioCamera2D *c);

uint64_t studio_camera2d_hash(const StudioCamera2D *c, uint64_t seed);
bool studio_camera2d_write_fp(const StudioCamera2D *c, FILE *fp);
bool studio_camera2d_save(const StudioCamera2D *c, const char *scene_path);
int studio_camera2d_load(StudioCamera2D *c, const char *scene_path);

/** @brief Tam piksel kamera hareketi titreşim ve kayma ölçüm özeti. */
typedef struct {
  /** @brief Piksel merkezlerinden en büyük alt-piksel sapma (px). */
  float max_subpixel_err;
  /** @brief İki sabit nesne arasındaki en büyük göreli kayma (px). */
  float max_rel_drift_px;
  /** @brief Doğrusal yörüngeden en büyük adım sapması (px). */
  float max_step_err_px;
  /** @brief Gözlenen genişlik farkı (en büyük - en küçük, px). */
  int width_jitter_px;
  /** @brief Gözlenen yükseklik farkı (en büyük - en küçük, px). */
  int height_jitter_px;
  /** @brief Baskın hareket yönüne ters adım sayısı. */
  int reversals;
  /** @brief Değerlendirilen örnek (kare) sayısı. */
  int samples;
} StudioPixelJitterReport;

/**
 * @brief Sabit nesnelerin ekran konum ve boyut serisinden titreşim ölçer.
 * @param screen_pos_a Birinci nesnenin kare başına ekran konum dizisi.
 * @param screen_pos_b İsteğe bağlı ikinci nesne konum dizisi (NULL olabilir).
 * @param widths_px İsteğe bağlı nesne piksel genişlik dizisi (NULL olabilir).
 * @param heights_px İsteğe bağlı nesne piksel yükseklik dizisi (NULL olabilir).
 * @param count Kare sayısı.
 * @param out Ölçüm sonucunu alan yapı.
 */
void studio_camera2d_measure_jitter(const MtVec2 *screen_pos_a,
                                    const MtVec2 *screen_pos_b,
                                    const int *widths_px, const int *heights_px,
                                    int count, StudioPixelJitterReport *out);

/** @brief Harita sınırında kamera geçişi, taşma ve görünürlük ölçüm özeti. */
typedef struct {
  /** @brief X ekseninde harita sınırı dışına en büyük taşma (dünya birimi). */
  float max_overshoot_x;
  /** @brief Y ekseninde harita sınırı dışına en büyük taşma (dünya birimi). */
  float max_overshoot_y;
  /** @brief Ardışık iki kare arasındaki en büyük kamera sıçraması. */
  float max_step_delta;
  /** @brief Kameranın etkin sınıra temas ettiği kare sayısı. */
  int clamped_frames;
  /** @brief Baskın hareket yönüne ters adım (sekme) sayısı. */
  int reversals;
  /** @brief Tüm karelerde hedef görünüm alanı içinde kaldı mı? */
  bool target_always_visible;
  /** @brief Değerlendirilen kare sayısı. */
  int samples;
} StudioCamBoundReport;

/**
 * @brief Kamerayı ölü bölge, sönümleme, görünüm yarı boyutu ve sarsıntı
 * kırpmasıyla harita sınırları içinde bir adım ilerletir.
 * @param c Güncellenecek 2D kamera durumu.
 * @param target_pos Takip hedefi dünya konumu.
 * @param has_target Geçerli takip hedefi var mı?
 * @param dt Pozitif adım süresi (saniye).
 * @param view_world Görünüm genişlik ve yüksekliği (dünya birimi).
 */
void studio_camera2d_step_clamped(StudioCamera2D *c, MtVec2 target_pos,
                                  bool has_target, float dt, MtVec2 view_world);

/**
 * @brief Kamera konum dizisini harita sınırları ve görünüm boyutuna göre
 * ölçer.
 * @param cam_positions Kare başına kamera merkez konumları.
 * @param targets İsteğe bağlı hedef konum dizisi (NULL olabilir).
 * @param count Kare sayısı.
 * @param map_bounds Harita dünya sınır kutusu.
 * @param view_world Görünüm genişlik ve yüksekliği (dünya birimi).
 * @param out Ölçüm sonucunu alan yapı.
 */
void studio_camera2d_measure_boundary(const MtVec2 *cam_positions,
                                      const MtVec2 *targets, int count,
                                      MtAabb2 map_bounds, MtVec2 view_world,
                                      StudioCamBoundReport *out);

/* =========================================================================
 * Stage 13: Auto-Tiling, Chunk Culling & 2D Platformer/Top-Down Physics
 * ========================================================================= */

typedef struct {
  int cx0, cy0, cx1, cy1;
  int visible_chunks;
} StudioChunkRange;

typedef enum {
  STUDIO_PMAT_DEFAULT = 0,
  STUDIO_PMAT_ICE = 1,
  STUDIO_PMAT_BOUNCY = 2,
  STUDIO_PMAT_STICKY = 3
} StudioPhysMaterialKind;

typedef struct {
  StudioPhysMaterialKind kind;
  float friction;
  float restitution;
} StudioPhysMaterial;

typedef struct {
  MtVec2 pos;
  MtVec2 vel;
  bool grounded;
  float coyote_timer;
  float coyote_duration;
  float jump_buffer_timer;
  float jump_buffer_duration;
  float jump_speed;
  float gravity;
  float max_slope_deg;
} StudioPlatformerBody;

uint8_t studio_autotile_mask4(const uint8_t *grid, int w, int h, int x, int y,
                              uint8_t tile_id);
uint8_t studio_autotile_mask8(const uint8_t *grid, int w, int h, int x, int y,
                              uint8_t tile_id);
int studio_autotile_blob47_index(uint8_t mask8);
StudioChunkRange studio_tilemap_visible_chunks(int map_w, int map_h,
                                               int chunk_size, float tile_size,
                                               MtRect view_world);
StudioPhysMaterial studio_phys_material_preset(StudioPhysMaterialKind kind);
bool studio_phys_oneway_collide(float prev_bottom_y, float curr_bottom_y,
                                float platform_top_y, float vel_y, bool y_up);
MtVec2 studio_phys_project_slope(MtVec2 velocity, MtVec2 surface_normal,
                                 float max_slope_deg, bool *walkable);
void studio_platformer_init(StudioPlatformerBody *b);
bool studio_platformer_step(StudioPlatformerBody *b, bool grounded_now,
                            bool jump_pressed, float move_x, float move_speed,
                            float dt);

/* =========================================================================
 * Stage 14: 2D Particle Emitters & Normal-Map Material Shading (.particles)
 * ========================================================================= */

typedef enum {
  STUDIO_PARTICLE_FIRE = 0,
  STUDIO_PARTICLE_SMOKE = 1,
  STUDIO_PARTICLE_SPARKS = 2,
  STUDIO_PARTICLE_RAIN = 3,
  STUDIO_PARTICLE_EXPLOSION = 4,
  STUDIO_PARTICLE_PRESET_COUNT = 5
} StudioParticlePreset;

typedef enum {
  STUDIO_BLEND_ALPHA = 0,
  STUDIO_BLEND_ADDITIVE = 1,
  STUDIO_BLEND_MULTIPLY = 2
} StudioBlendMode;

typedef struct {
  StudioBlendMode blend;
  float emissive;
  float metallic;
  float roughness;
  char normal_map[128];
  char shader_tag[32];
} StudioSpriteMaterial;

typedef struct {
  MtVec2 pos;
  MtVec2 vel;
  MtVec2 gravity;
  float age;
  float lifetime;
  float size_start;
  float size_end;
  uint32_t color_start;
  uint32_t color_end;
  StudioParticlePreset preset;
  bool alive;
} StudioParticle;

typedef struct {
  uint32_t node_id;
  StudioParticlePreset preset;
  MtVec2 pos;
  float rate;
  float lifetime;
  float speed_min;
  float speed_max;
  float angle_min_deg;
  float angle_max_deg;
  MtVec2 gravity;
  float size_start;
  float size_end;
  uint32_t color_start_hex;
  uint32_t color_end_hex;
  bool looping;
  bool enabled;
  float spawn_accum;
} StudioParticleEmitter;

typedef struct {
  StudioParticleEmitter *emitters;
  int emitter_count;
  int emitter_capacity;
  StudioParticle *pool;
  int pool_capacity;
  int active_count;
  uint32_t rng_state;
} StudioParticleBank;

void studio_particles_init(StudioParticleBank *b, int pool_cap);
void studio_particles_clear(StudioParticleBank *b);
void studio_particles_free(StudioParticleBank *b);
bool studio_particles_copy(StudioParticleBank *dst,
                           const StudioParticleBank *src);
StudioParticleEmitter studio_particle_preset(StudioParticlePreset preset);
int studio_particles_add_emitter(StudioParticleBank *b,
                                 StudioParticleEmitter e);
void studio_particles_burst(StudioParticleBank *b, int emitter_idx, int count);
void studio_particles_step(StudioParticleBank *b, float dt);
uint64_t studio_particles_hash(const StudioParticleBank *b, uint64_t seed);
bool studio_particles_write_fp(const StudioParticleBank *b, FILE *fp);
bool studio_particles_save(const StudioParticleBank *b, const char *scene_path);
int studio_particles_load(StudioParticleBank *b, const char *scene_path);
typedef struct {
  float x;
  float y;
  float z;
} StudioNormal3;

MtColor studio_light2d_normal_shade(MtColor albedo, StudioNormal3 normal_ts,
                                    MtVec2 frag_pos, MtVec2 light_pos,
                                    float light_z, float radius,
                                    MtColor light_color, float intensity,
                                    const StudioSpriteMaterial *mat);

/* =========================================================================
 * Stage 15: Visual State Machines (FSM), Timers & Save/Load Slots (.fsm)
 * ========================================================================= */

typedef struct {
  char from_state[32];
  char event_name[32];
  char to_state[32];
} StudioFsmTransition;

typedef struct {
  uint32_t node_id;
  char initial_state[32];
  char current_state[32];
  StudioFsmTransition transitions[16];
  int transition_count;
} StudioNodeFsm;

typedef struct {
  StudioNodeFsm *items;
  int count;
  int capacity;
} StudioFsmBank;

typedef struct {
  char name[32];
  float duration;
  float elapsed;
  bool repeat;
  bool active;
  int fired_count;
} StudioTimerItem;

typedef struct {
  StudioTimerItem items[32];
  int count;
} StudioTimerBank;

/** @brief Studio save slot key-value storage limits. */
enum {
  STUDIO_SAVE_VAR_MAX = 128,
  STUDIO_SAVE_KEY_MAX = 48,
  STUDIO_SAVE_VAL_MAX = 96
};

typedef struct {
  char key[STUDIO_SAVE_KEY_MAX];
  char value[STUDIO_SAVE_VAL_MAX];
} StudioSaveVar;

/** @brief Desteklenen stüdyo kayıt yuvası biçim sürümleri. */
enum { STUDIO_SAVE_VERSION_V1 = 1U, STUDIO_SAVE_VERSION_V2 = 2U };

typedef struct {
  char scene_name[128];
  MtVec2 player_pos;
  StudioSaveVar vars[STUDIO_SAVE_VAR_MAX];
  int var_count;
  /** @brief Captured persistent MtVarStore entries (up to MT_VAR_STORE_MAX). */
  MtVarPersistSnapshot persistent_vars;
  /** @brief True when save explicitly carries a pvars snapshot section. */
  bool has_persistent_vars;
  /** @brief Bellekteki kayıt yuvasının biçim sürümü (1 veya 2). */
  uint32_t version;
  /** @brief Diskten okunan özgün biçim sürümü (göç denetimi için). */
  uint32_t source_version;
} StudioSaveSlot;

void studio_fsm_init(StudioFsmBank *b);
void studio_fsm_clear(StudioFsmBank *b);
void studio_fsm_free(StudioFsmBank *b);
bool studio_fsm_copy(StudioFsmBank *dst, const StudioFsmBank *src);
int studio_fsm_get_or_add(StudioFsmBank *b, uint32_t node_id,
                          const char *initial_state);
bool studio_fsm_add_transition(StudioFsmBank *b, uint32_t node_id,
                               const char *from_state, const char *event_name,
                               const char *to_state);
bool studio_fsm_trigger(StudioFsmBank *b, uint32_t node_id,
                        const char *event_name);
const char *studio_fsm_state(const StudioFsmBank *b, uint32_t node_id);
uint64_t studio_fsm_hash(const StudioFsmBank *b, uint64_t seed);
bool studio_fsm_write_fp(const StudioFsmBank *b, FILE *fp);
bool studio_fsm_save(const StudioFsmBank *b, const char *scene_path);
int studio_fsm_load(StudioFsmBank *b, const char *scene_path);

void studio_timers_init(StudioTimerBank *tb);
int studio_timers_start(StudioTimerBank *tb, const char *name, float duration,
                        bool repeat);
int studio_timers_step(StudioTimerBank *tb, float dt);
int studio_timers_fired(const StudioTimerBank *tb, const char *name);

void studio_save_slot_init(StudioSaveSlot *slot);
bool studio_save_slot_set(StudioSaveSlot *slot, const char *key,
                          const char *value);
/** @brief Kayıt yuvasından belirtilen anahtarı siler. */
bool studio_save_slot_remove(StudioSaveSlot *slot, const char *key);
const char *studio_save_slot_get(const StudioSaveSlot *slot, const char *key);
bool studio_save_slot_write(const StudioSaveSlot *slot, const char *file_path);
/** @brief Kayıt yuvasını belirtilen sürüm başlığıyla (v2 sağlama toplamlı)
 * atomik yazar. */
bool studio_save_slot_write_versioned(const StudioSaveSlot *slot,
                                      uint32_t version, const char *file_path);
int studio_save_slot_read(StudioSaveSlot *slot, const char *file_path);
/** @brief Sürümlü kayıt yuvasını okur, v1->v2 göçünü uygular (0 yok, 1 ok, -1
 * hata). */
int studio_save_slot_read_migrated(StudioSaveSlot *slot, const char *file_path,
                                   uint32_t max_version);

/** @brief Writes authored MtVarStore definitions (.vars, mathot-vars-v1) to fp.
 */
bool studio_vars_write_fp(const MtVarStore *store, FILE *fp);
/** @brief Atomically writes `<scene_path>.vars` (mathot-vars-v1). */
bool studio_vars_save(const MtVarStore *store, const char *scene_path);
/** @brief Loads `<scene_path>.vars` atomically (0 missing, 1 ok, -1 error). */
int studio_vars_load(MtVarStore *store, const char *scene_path);

/* =========================================================================
 * Stage 16: 2D A* Pathfinding, Animation Event Markers & 2D Skeleton FK
 * ========================================================================= */

typedef struct {
  int x;
  int y;
} StudioGridCell;

typedef struct {
  uint32_t time_ms;
  char event_name[32];
  char payload[64];
} StudioAnimEvent;

typedef struct {
  StudioAnimEvent items[32];
  int count;
} StudioAnimEventTrack;

typedef struct {
  char name[32];
  int parent_index; /* -1 = root */
  MtVec2 local_pos;
  float local_rot_rad;
  float length;
  MtVec2 world_pos;
  MtVec2 world_tip;
  float world_rot_rad;
} StudioBone2D;

typedef struct {
  StudioBone2D bones[32];
  int count;
} StudioSkeleton2D;

int studio_nav2d_find_path(const uint8_t *blocked, int w, int h,
                           StudioGridCell start, StudioGridCell goal,
                           StudioGridCell *out_path, int max_steps);
bool studio_anim_events_add(StudioAnimEventTrack *tr, uint32_t time_ms,
                            const char *event_name, const char *payload);
typedef struct {
  uint32_t prev_ms;
  uint32_t curr_ms;
  uint32_t duration_ms;
  bool first_step;
  bool looped;
} StudioAnimEventQuery;

int studio_anim_events_collect(const StudioAnimEventTrack *tr, uint32_t prev_ms,
                               uint32_t curr_ms, bool looped,
                               uint32_t duration_ms, int *out_indices,
                               int max_out);
int studio_anim_events_collect_cycle(const StudioAnimEventTrack *tr,
                                     StudioAnimEventQuery query,
                                     uint32_t *fired_mask, int *out_indices,
                                     int max_out);
void studio_skeleton2d_init(StudioSkeleton2D *sk);
int studio_skeleton2d_add_bone(StudioSkeleton2D *sk, const char *name,
                               int parent_idx, MtVec2 local_pos,
                               float local_rot_rad, float length);
void studio_skeleton2d_solve_fk(StudioSkeleton2D *sk, MtVec2 root_pos,
                                float root_rot_rad);

/* =========================================================================
 * Stage 17: C23 Hot-Reload Module Loader & SDK Bridge
 * ========================================================================= */

enum {
  STUDIO_HOT_ABI_V1 = MT_SDK2D_ABI_V1,
  STUDIO_HOT_ABI_V2 = MT_SDK2D_ABI_V2
};

typedef MtHotModuleApi StudioHotModuleApi;

typedef struct {
  char module_path[1150];
  char active_copy_path[1200];
  void *dl_handle;
  StudioHotModuleApi api;
  int64_t last_mtime_ns;
  uint32_t reload_generation;
  bool loaded;
} StudioHotModule;

void studio_hot_module_init(StudioHotModule *hm);
void studio_hot_module_unload(StudioHotModule *hm);
bool studio_hot_module_bind_api(StudioHotModule *hm,
                                const StudioHotModuleApi *api, void *user_ctx);
bool studio_hot_module_hot_swap(StudioHotModule *hm,
                                const StudioHotModuleApi *next_api,
                                void *user_ctx);
bool studio_hot_module_load_so(StudioHotModule *hm, const char *so_path,
                               void *user_ctx);
bool studio_hot_module_needs_reload(const StudioHotModule *hm);
const MtSdkStateSchema *studio_hot_module_schema(const StudioHotModule *hm,
                                                 void *user_ctx);
/* Use only with the validated schema from studio_hot_module_schema, before
 * reload. */
bool studio_hot_schema_read(const MtSdkStateSchema *schema, size_t index,
                            MtSdkFieldValue *out);
bool studio_hot_module_field_get(const StudioHotModule *hm, void *user_ctx,
                                 size_t index, MtSdkFieldValue *out);
bool studio_hot_module_field_set(StudioHotModule *hm, void *user_ctx,
                                 size_t index, const MtSdkFieldValue *value);

/* C23 oyun modülü tek-tık şablon oluşturma ve canlı derleme */
typedef struct {
  char script[1150];
  char include_dir[1100];
  char output_dir[1100];
  char library[1150];
  bool starter;
} StudioC23Paths;

bool studio_c23_project_paths(const char *directory, StudioC23Paths *paths);
bool studio_c23_build_module(StudioHotModule *hm, const StudioC23Paths *paths,
                             void *ctx, char *err_buf, size_t err_cap);
bool studio_c23_init_script(const char *project_dir, const char *sdk_header_src,
                            char *out_script_path, size_t out_cap);
bool studio_c23_compile_so(const char *script_path, const char *include_dir,
                           const char *out_so_path, char *err_buf,
                           size_t err_cap);

/* =========================================================================
 * Stage 18: Smart Asset Pipeline, Persistent IDs & Atlas Packer (.meta)
 * ========================================================================= */

typedef enum {
  STUDIO_ASSET_IMAGE = 0,
  STUDIO_ASSET_AUDIO = 1,
  STUDIO_ASSET_SCENE = 2,
  STUDIO_ASSET_SHADER = 3,
  STUDIO_ASSET_OTHER = 4
} StudioAssetKind;

typedef struct {
  uint64_t asset_id;
  StudioAssetKind kind;
  char rel_path[192];
  uint64_t content_hash;
  int64_t mtime_ns;
  bool missing;
  bool dirty_reimport;
  MtAssetImportMeta import_meta;
} StudioAssetRecord;

typedef struct {
  StudioAssetRecord *items;
  int count;
  int capacity;
  uint64_t next_id;
} StudioAssetRegistry;

typedef struct {
  int w;
  int h;
  int out_x;
  int out_y;
} StudioAtlasPackRect;

void studio_asset_reg_init(StudioAssetRegistry *reg);
void studio_asset_reg_free(StudioAssetRegistry *reg);
uint64_t studio_asset_reg_register(StudioAssetRegistry *reg,
                                   const char *rel_path, StudioAssetKind kind,
                                   uint64_t content_hash, int64_t mtime_ns);
int studio_asset_reg_find_id(const StudioAssetRegistry *reg, uint64_t asset_id);
int studio_asset_reg_find_path(const StudioAssetRegistry *reg,
                               const char *rel_path);
bool studio_asset_reg_relocate(StudioAssetRegistry *reg, uint64_t asset_id,
                               const char *new_rel_path);
bool studio_asset_reg_check_reimport(StudioAssetRegistry *reg,
                                     uint64_t asset_id, uint64_t new_hash,
                                     int64_t new_mtime_ns);
/** @brief Sahne ve sistemler arası varlık bağımlılık özeti. */
typedef struct {
  /** @brief Toplam taranan varlık referansı sayısı. */
  int total_refs;
  /** @brief Eksik, bozuk veya türü uyumsuz referans sayısı. */
  int broken_refs;
  /** @brief Sahne nesnesi sprite referansı sayısı. */
  int node_refs;
  /** @brief Animasyon klibi PNG karesi referansı sayısı. */
  int anim_refs;
  /** @brief Kural motoru ses dosyası referansı sayısı. */
  int rule_refs;
  /** @brief Oyun içi UI görsel bileşeni referansı sayısı. */
  int ui_refs;
  /** @brief Kayıt defterinde diskte eksik işaretlenen varlık sayısı. */
  int missing_assets;
} StudioAssetDepSummary;

/** @brief Kayıtlı tüm varlıkları tarama öncesi eksik olarak işaretler. */
void studio_asset_reg_mark_all_missing(StudioAssetRegistry *reg);
/** @brief Eksik varlıklar içinde tür ve içerik özetine göre tekil eşleşme bulur
 * (-1 yok/belirsiz). */
int studio_asset_reg_find_missing_by_hash(const StudioAssetRegistry *reg,
                                          StudioAssetKind kind,
                                          uint64_t content_hash);
/** @brief Kayıt defterindeki eksik işaretli varlık sayısını döndürür. */
int studio_asset_reg_count_missing(const StudioAssetRegistry *reg);
/** @brief Verilen göreli yoldaki kaydı kaldırır; next_id monoton kalır. */
bool studio_asset_reg_remove_path(StudioAssetRegistry *reg,
                                  const char *rel_path);
/** @brief Eksik işaretli tüm kayıtları kaldırıp silinen adedi döndürür. */
int studio_asset_reg_prune_missing(StudioAssetRegistry *reg);
bool studio_asset_reg_save(const StudioAssetRegistry *reg,
                           const char *meta_path);
int studio_asset_reg_load(StudioAssetRegistry *reg, const char *meta_path);
/** @brief Sets explicit import metadata for a registered image asset. */
bool studio_asset_reg_set_import_meta(StudioAssetRegistry *reg,
                                      const char *rel_path,
                                      MtAssetImportMeta meta);
/** @brief Reads import metadata for a registered image asset (false if absent).
 */
bool studio_asset_reg_get_import_meta(const StudioAssetRegistry *reg,
                                      const char *rel_path,
                                      MtAssetImportMeta *out_meta);
/** @brief Computes deterministic FNV-1a digest of explicit image import
 * metadata.
 */
uint64_t studio_asset_reg_import_meta_hash(const StudioAssetRegistry *reg);
bool studio_atlas_pack_rects(StudioAtlasPackRect *rects, int count, int padding,
                             int *out_atlas_w, int *out_atlas_h);

/* =========================================================================
 * Stage 19: Live Frame-Stepper, Debug Overlays & p50/p95 Profiler
 * ========================================================================= */

enum { STUDIO_PROF_HISTORY = 128 };

typedef struct {
  float frame_ms;
  uint32_t draw_calls;
  uint32_t alloc_count;
} StudioProfSample;

typedef struct {
  float avg_ms;
  float p50_ms;
  float p95_ms;
  float max_ms;
  uint32_t avg_draws;
  /** @brief Profil penceresindeki en yüksek çizim çağrısı sayısı. */
  uint32_t max_draws;
  /** @brief Etkin çizim çağrısı bütçesi (0 = kapalı). */
  uint32_t draw_budget;
  /** @brief Bütçeyi aşan toplam kare sayısı. */
  uint64_t budget_exceeded;
  /** @brief Son kaydedilen kare çizim bütçesini aştı mı? */
  bool over_budget;
  int sample_count;
  /** @brief Son kaydedilen tahmini çalışma belleği (KB). */
  uint32_t last_mem_kb;
  /** @brief Profil penceresindeki en yüksek tahmini bellek (KB). */
  uint32_t peak_mem_kb;
} StudioProfStats;

typedef struct {
  bool paused;
  int pending_steps;
  uint64_t stepped_frames;
  bool show_colliders;
  bool show_lights;
  bool show_nav_grid;
  bool show_camera_bounds;
  bool show_skeleton;
  /** @brief Kare başına azami çizim çağrısı bütçesi (0 = kapalı). */
  uint32_t draw_call_budget;
  /** @brief Bütçeyi aşan toplam kaydedilmiş kare sayısı. */
  uint64_t budget_exceeded_frames;
  StudioProfSample samples[STUDIO_PROF_HISTORY];
  int head;
  int count;
} StudioLiveDebugger;

void studio_debug_init(StudioLiveDebugger *dbg);
void studio_debug_set_paused(StudioLiveDebugger *dbg, bool paused);
void studio_debug_request_step(StudioLiveDebugger *dbg, int frames);
bool studio_debug_should_advance(StudioLiveDebugger *dbg);
void studio_debug_record_frame(StudioLiveDebugger *dbg, float frame_ms,
                               uint32_t draw_calls, uint32_t alloc_count);
/** @brief Çizim çağrısı bütçesini ayarlar ve aşım sayacını sıfırlar. */
void studio_debug_set_draw_budget(StudioLiveDebugger *dbg, uint32_t max_draws);
StudioProfStats studio_debug_compute_stats(const StudioLiveDebugger *dbg);

/** @brief Deterministik girdi kaydı, oynatımı ve regresyon dışa aktarım
 * oturumu. */
typedef struct {
  /** @brief MtReplayLog tabanlı zaman damgalı girdi günlüğü. */
  MtReplayLog log;
  /** @brief Aktif kayıt kipinde mi? */
  bool recording;
  /** @brief Aktif geri oynatma kipinde mi? */
  bool playing_back;
  /** @brief Geri oynatma olay dizini. */
  size_t playback_cursor;
  /** @brief Geçen oturum süresi (ns). */
  uint64_t elapsed_ns;
  /** @brief Aktif eksen tuş bit maskesi (bit 0..3: L/R/D/U). */
  uint32_t held_mask;
  /** @brief Son tamamlanan kayıt veya oynatma durum özeti. */
  uint64_t last_state_hash;
  /** @brief Son kaydedilen veya yüklenen .mtrply yolu. */
  char last_path[512];
} StudioReplaySession;

/** @brief Tekrar oynatma oturumunu sıfırlar. */
void studio_replay_init(StudioReplaySession *rs);
/** @brief Tekrar oynatma oturumunun belleğini serbest bırakır. */
void studio_replay_free(StudioReplaySession *rs);
/** @brief Verilen tohumla yeni deterministik kayıt oturumu başlatır. */
void studio_replay_start_record(StudioReplaySession *rs, uint64_t seed);
/** @brief Kayıt veya geri oynatmayı durdurur. */
void studio_replay_stop(StudioReplaySession *rs);
/** @brief Tekrar oynatma kaydında taşınan ek eylem bitleri. */
enum { STUDIO_REPLAY_ACT_JUMP = 1U << 0, STUDIO_REPLAY_ACT_INTERACT = 1U << 1 };

/** @brief Bir sabit adımda değişen eksen tuşlarını MtReplayLog içine kaydeder.
 */
bool studio_replay_record_axis(StudioReplaySession *rs, uint64_t tick_ns,
                               int dx, int dy);
/** @brief Eksen ve ek eylem bitlerini MtReplayLog içine kaydeder. */
bool studio_replay_record_frame(StudioReplaySession *rs, uint64_t tick_ns,
                                int dx, int dy, uint32_t action_bits);
/** @brief Kaydedilmiş olayları baştan deterministik geri oynatmaya hazırlar. */
void studio_replay_start_playback(StudioReplaySession *rs);
/** @brief Bir sabit adım için oynatma eksen girdisini üretir. */
bool studio_replay_step_axis(StudioReplaySession *rs, uint64_t tick_ns,
                             int *out_dx, int *out_dy);
/** @brief Bir sabit adım için oynatma eksen ve eylem bitlerini üretir. */
bool studio_replay_step_frame(StudioReplaySession *rs, uint64_t tick_ns,
                              int *out_dx, int *out_dy,
                              uint32_t *out_action_bits);
/** @brief Tekrar oynatma eksen/eylem durumunu StudioInputMap üzerine uygular.
 */
void studio_replay_apply_to_input(StudioInputMap *m, int dx, int dy,
                                  uint32_t action_bits);
/** @brief Kayıt günlüğünü .mtrply dosyasına kaydeder. */
bool studio_replay_save_file(const StudioReplaySession *rs, const char *path);
/** @brief .mtrply dosyasını doğrular ve oturuma yükler. */
bool studio_replay_load_file(StudioReplaySession *rs, const char *path);
/** @brief Çalışma anı sahnesi ve puan için deterministik FNV-1a özeti üretir.
 */
uint64_t studio_replay_runtime_hash(const MtEditorScene *sc, int64_t score);

/** @brief Inputs to the unified deterministic runtime state digest. */
typedef struct {
  const MtEditorScene *scene; /**< Active scene or preview runtime nodes. */
  const MtVarStore *vars;     /**< Active variable store (persistent vars). */
  const StudioFsmBank *fsm;   /**< Active FSM states (optional). */
  int64_t score;              /**< Active score value. */
} StudioRuntimeDigestInput;

/** @brief Computes the unified deterministic 64-bit FNV-1a state digest across
 * scene nodes, all persistent MtVarStore variables, FSM states, and score. */
uint64_t studio_replay_state_hash(const StudioRuntimeDigestInput *in);
/** @brief Tekrar oynatma kaydından mathot-replay-test-v1 regresyon dosyası
 * üretir. */
bool studio_replay_export_regression(const StudioReplaySession *rs,
                                     const char *replay_path,
                                     const char *scene_path,
                                     uint64_t expected_hash,
                                     int64_t expected_score,
                                     const char *out_test_path);

/* =========================================================================
 * Stage 20: Standalone .pak Archiver & Cross-Platform Bundle Verification
 * ========================================================================= */

typedef struct {
  char path[128];
  const void *data;
  uint32_t size;
} StudioPakInputEntry;

typedef struct {
  char path[128];
  uint64_t offset;
  uint32_t size;
  uint64_t fnv1a_64;
} StudioPakIndexEntry;

typedef struct {
  StudioPakIndexEntry *entries;
  int count;
} StudioPakIndex;

uint64_t studio_pak_hash_bytes(const void *data, size_t n);
bool studio_pak_write(const char *pak_path, const StudioPakInputEntry *entries,
                      int count);
int studio_pak_read_index(const char *pak_path, StudioPakIndex *out_index);
void studio_pak_index_free(StudioPakIndex *idx);
bool studio_pak_extract_entry(const char *pak_path, const StudioPakIndex *idx,
                              const char *entry_path, void **out_data,
                              uint32_t *out_size);
bool studio_pak_unpack_to_dir(const char *pak_path, const char *dest_dir);

/* =========================================================================
 * Wave 4 (D4.2): AI/Pathfinding Agents (.ai) & MtScriptVm Live Hot-Reload
 * ========================================================================= */

/** @brief En fazla sahne içi AI ajan ve VM komut sayıları. */
enum { STUDIO_AI_AGENTS_MAX = 32, STUDIO_VM_CODE_MAX = 128 };

/** @brief AI ajan davranış kipi. */
typedef enum {
  /** @brief Hedefe A* yoluyla yaklaşır. */
  STUDIO_AI_CHASE = 0,
  /** @brief İki devriye noktası arasında gidip gelir. */
  STUDIO_AI_PATROL = 1,
  /** @brief Hedeften uzaklaşır. */
  STUDIO_AI_FLEE = 2
} StudioAiMode;

/** @brief Tek bir sahne nesnesine bağlı AI ve yol bulma bileşeni. */
typedef struct {
  /** @brief Bağlı sahne nesnesi kimliği. */
  uint64_t node_id;
  /** @brief Takip veya kaçış hedef nesnesi (0 ise ilk farklı nesne). */
  uint64_t target_id;
  /** @brief Etkin davranış kipi. */
  StudioAiMode mode;
  /** @brief Hareket hızı (birim / sn). */
  float speed;
  /** @brief Algılama yarıçapı (0 ise sınırsız). */
  float aggro_radius;
  /** @brief Devriye başlangıç noktası. */
  MtVec2 patrol_a;
  /** @brief Devriye bitiş noktası. */
  MtVec2 patrol_b;
  /** @brief Geçici çalışma durumu: B noktasına mı ilerliyor? */
  bool patrol_to_b;
  /** @brief Geçici çalışma durumu: hesaplanan A* hücre yolu. */
  StudioGridCell path[64];
  /** @brief Geçici çalışma durumu: etkin yol uzunluğu. */
  int path_len;
  /** @brief Geçici çalışma durumu: A* yeniden planlama sayacı. */
  uint32_t replan_tick;
} StudioAiAgent;

/** @brief Sahne AI ajan koleksiyonu (.ai, mathot-ai-v1). */
typedef struct {
  /** @brief Kayıtlı AI ajanları. */
  StudioAiAgent items[STUDIO_AI_AGENTS_MAX];
  /** @brief Etkin AI ajan sayısı. */
  int count;
} StudioAiBank;

/** @brief MtScriptVm canlı yükleme ve yürütme bağlamı (.mtvm). */
typedef struct {
  /** @brief Yüklü .mtvm dosya yolu. */
  char path[512];
  /** @brief Derlenmiş baytkod komutları. */
  MtVmInstr code[STUDIO_VM_CODE_MAX];
  /** @brief Geçerli komut sayısı. */
  size_t length;
  /** @brief Canlı yenileme içerik damgası. */
  MtFileStamp stamp;
  /** @brief Son yürütme sonucu. */
  MtVmResult last_result;
  /** @brief Son derleme veya çalışma zamanı hatası. */
  char last_error[96];
  /** @brief Başarılı yükleme / canlı yenileme sayısı. */
  uint32_t reload_count;
  /** @brief Geçerli program yüklü mü? */
  bool loaded;
} StudioScriptVm;

/** @brief AI bankasını sıfırlar. */
void studio_ai_bank_init(StudioAiBank *b);
/** @brief AI bankasındaki tüm ajanları temizler. */
void studio_ai_bank_clear(StudioAiBank *b);
/** @brief Nesne kimliğine göre AI ajan dizinini bulur (-1 yoksa). */
int studio_ai_bank_find(const StudioAiBank *b, uint64_t node_id);
/** @brief AI ajanı ekler veya günceller. */
int studio_ai_bank_set(StudioAiBank *b, StudioAiAgent agent);
/** @brief Nesneye bağlı AI ajanını siler. */
bool studio_ai_bank_remove(StudioAiBank *b, uint64_t node_id);
/** @brief Kalıcı AI alanları üzerinden FNV-1a sağlama özeti üretir. */
uint64_t studio_ai_bank_hash(const StudioAiBank *b, uint64_t seed);
/** @brief AI bankasını açık dosya akışına mathot-ai-v1 biçiminde yazar. */
bool studio_ai_bank_write_fp(const StudioAiBank *b, FILE *fp);
/** @brief AI bankasını <sahne>.ai dosyasına atomik kaydeder. */
bool studio_ai_bank_save(const StudioAiBank *b, const char *scene_path);
/** @brief <sahne>.ai dosyasını doğrular ve yükler (0 yok, 1 ok, -1 hata). */
int studio_ai_bank_load(StudioAiBank *b, const char *scene_path);
/** @brief Metin tabanlı .mtvm baytkodunu doğrular ve derler. */
bool studio_vm_assemble_text(const char *src, MtVmInstr *out, size_t cap,
                             size_t *out_len, char *err, size_t err_cap);
/** @brief .mtvm dosyasını derler ve canlı damgasını günceller. */
bool studio_vm_load_file(StudioScriptVm *vm, const char *path);
/** @brief İçerik değiştiyse .mtvm dosyasını güvenle yeniden yükler. */
bool studio_vm_poll_reload(StudioScriptVm *vm);
/** @brief Proje scripts/scene.mtvm başlangıç betiğini oluşturur. */
bool studio_vm_write_starter(const char *project_dir, char *out_path,
                             size_t cap);
/** @brief Giriş yazmaçları (0..7) ve adım sınırıyla VM programını yürütür. */
MtResult studio_vm_exec(StudioScriptVm *vm, const int64_t init_vars[8],
                        size_t max_steps);

#endif
