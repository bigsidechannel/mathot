#ifndef MATHOT_STUDIO_API_H
#define MATHOT_STUDIO_API_H

bool studio_edit_init(Studio *s);
bool studio_reserve_scenes(Studio *s, size_t n);
void studio_edit_free(Studio *s);
void studio_backup_play_state(Studio *s);
void studio_restore_play_state(Studio *s);
uint64_t studio_scene_nodes_hash(const MtEditorScene *scene);
uint64_t studio_systems_combined_hash(const Studio *s);
void studio_sys_hist_reset(Studio *s);
void studio_sys_hist_push(Studio *s);
bool studio_sys_hist_undo(Studio *s);
bool studio_sys_hist_redo(Studio *s);
bool studio_sys_hist_matches_undo(const Studio *s, uint64_t before_scene_h);
bool studio_sys_hist_matches_redo(const Studio *s, uint64_t after_scene_h);
bool studio_reserve_layers(Studio *s, size_t count);
bool studio_reserve_meta(Studio *s, size_t count);
bool studio_reserve_prefabs(Studio *s, size_t count);
bool studio_load_ui(Studio *s);
bool studio_load_sample_assets(Studio *s);
bool studio_load(Studio *s);
/* These functions transfer ownership of a map, including its textures. */
bool studio_map_build(Studio *s, MtMap2D *map, StudioMap **out);
bool studio_map_load(Studio *s, const char *scene, StudioMap **out);
void studio_map_free(StudioMap *world);
void studio_map_caption(MtMapSpan input, char *out, size_t size);
bool studio_nav_blocked(const Studio *s, int index);
bool studio_map_solid_at(const MtMap2D *map, MtVec2 point);
void studio_map_swap(Studio *s, StudioMap **other);
void studio_map_refresh_profiles(Studio *s);
bool studio_map_get_sheet_info(const Studio *s, uint32_t file_index,
                               MtAssetImportMeta *out_meta, int *out_pad_px,
                               MtTexture *out_texture);
void studio_map_draw(Studio *s, MtRect viewport, MtVec2 origin, float zoom);
void studio_map_guides(Studio *s, MtRect viewport, MtVec2 origin, float zoom);
void studio_gamepad_start(Studio *s);
void studio_gamepad_stop(Studio *s);
bool studio_gamepad_select(Studio *s, SDL_JoystickID id);
bool studio_gamepad_event(Studio *s, const SDL_Event *event, bool allow_input);
void studio_reload_assets(Studio *s);
/**
 * @brief Content Drawer klasör ağacını yüklü varlıklar ve proje dizininden
 *        yeniler; önceki daraltma durumlarını korur.
 * @param s Aktif stüdyo durumu.
 */
void studio_refresh_folders(Studio *s);
void studio_fill_folders(Studio *s, StudioFolder *out, int max_out,
                         int *out_count);
bool studio_runtime_start_play(Studio *s);
void studio_runtime_shutdown(Studio *s);
/** @brief Synchronizes legacy preview_score with s->var_store ("score"). */
void studio_vars_sync_score(Studio *s);
/** @brief Evaluates all UI v2 HUD bindings in the same fixed step/frame. */
void studio_sync_hud_bindings(Studio *s);
/**
 * @brief Bir varlık göreli yolunun verilen klasör (veya alt klasörleri)
 *        içinde olup olmadığını sınar.
 * @param asset_path Varlık göreli yolu (örn. "assets/a/hero.png").
 * @param folder_path Klasör göreli yolu (boşsa tüm varlıklar eşleşir).
 * @return Varlık ilgili klasör altındaysa true, aksi halde false.
 */
bool studio_asset_in_folder(const char *asset_path, const char *folder_path);
/** @brief Sahne, animasyon, kural ve UI içindeki varlık yolunu yeniden bağlar.
 */
/** @brief Proje içi varlık yeniden adlandırma/taşıma isteği. */
typedef struct {
  const char *old_path; /**< Mevcut assets/... göreli yolu. */
  const char *new_path; /**< Yeni assets/... göreli yolu. */
} StudioAssetRename;

/** @brief Varlığı bozmadan yerine yeniden içe aktarma isteği. */
typedef struct {
  const char *rel_path; /**< Hedef assets/... göreli yolu. */
  const char *src_path; /**< Diskteki yeni kaynak dosya yolu. */
} StudioAssetReimport;

int studio_relink_asset_path(Studio *s, const char *old_path,
                             const char *new_path);
bool studio_rename_asset(Studio *s, StudioAssetRename spec);
bool studio_reimport_asset(Studio *s, StudioAssetReimport spec);
bool studio_delete_asset(Studio *s, const char *rel_path);
int studio_asset_prune_missing_cache(Studio *s);
bool studio_check_asset_adv(Studio *s, bool reopen, char **args);
/** @brief project.meta kayıtlarını içerik özetiyle eşitler ve taşınan yolları
 * yeniden bağlar. */
int studio_asset_sync_registry(Studio *s);
/** @brief Sahne, animasyon, kural ve UI varlık bağımlılıklarını özetler. */
StudioAssetDepSummary studio_asset_collect_deps(const Studio *s);
void studio_unload(Studio *s);
void studio_audio_stop_all(Studio *s);
int studio_glyph(Uint32 ch);
Media *studio_find(Studio *s, const char *path);
void studio_import(Studio *s, const char *path);
/** @brief Imports an image asset with explicit validated import metadata. */
bool studio_import_with_meta(Studio *s, const char *path,
                             MtAssetImportMeta meta);
/** @brief Updates import metadata for an image asset atomically with rollback.
 */
bool studio_set_asset_import_meta(Studio *s, const char *rel_path,
                                  MtAssetImportMeta meta);
/** @brief Reads resolved import metadata for an image asset. */
bool studio_get_asset_import_meta(const Studio *s, const char *rel_path,
                                  MtAssetImportMeta *out_meta);
/** @brief Selects GPU texture filter for an asset profile and camera mode. */
MtFilterMode studio_filter_for_import_meta(const MtAssetImportMeta *meta,
                                           bool pixel_snap,
                                           MtFilterMode legacy_default);
/** @brief Selects GPU blend mode for an asset's alpha association mode. */
MtBlendMode studio_blend_for_import_meta(const MtAssetImportMeta *meta);
/** @brief Adjusts sprite/tile tint for straight vs premultiplied alpha. */
MtColor studio_tint_for_import_meta(MtColor tint,
                                    const MtAssetImportMeta *meta);
bool studio_listen(Studio *s, const Media *m);
bool studio_play_spatial_cue(Studio *s, const char *event_name, MtVec2 pos,
                             bool spatial);
bool studio_execute_ui_action(Studio *s, const char *action);
bool studio_quick_save_game(Studio *s);
bool studio_quick_load_game(Studio *s);
/** @brief Etkin sahne, puan, FSM, kural değişkeni ve düğüm durumunu yuvaya
 * yakalar. */
bool studio_save_slot_capture(const Studio *s, StudioSaveSlot *out);
/** @brief Kayıt yuvasındaki durumu çalışma anı sahnesi ve sistemlere uygular.
 */
bool studio_save_slot_apply(Studio *s, const StudioSaveSlot *slot);
/** @brief Alan 11 kayıt sürümü göçü ve C23 tekrar oynatma kabul testini
 * yürütür. */
bool studio_check_logic_adv(Studio *s, bool reopen, char **args);
void studio_sdk2d_bind_host(Studio *s);
bool studio_c23_init_project_script(Studio *s);
bool studio_c23_build_and_reload_project(Studio *s);
bool studio_draw(Studio *s);
/**
 * @brief Returns the human-readable status tooltip for a hit control,
 *        including explicit disabled reasons when `h.disabled` is true.
 * @param s Active Studio context.
 * @param h Hit record under the pointer.
 * @return Static null-terminated tooltip string.
 */
const char *studio_tooltip_for_hit(const Studio *s, Hit h);
bool studio_inside(MtRect r, MtVec2 p);
void studio_status(Studio *s, const char *text);
/** @brief Durum mesajını isteğe bağlı sahne nesnesi kimliğiyle konsola yazar.
 */
void studio_status_node(Studio *s, uint64_t node_id, const char *text);
/** @brief Stüdyo ve dinamik bankaların tahmini bellek kullanımını KB döndürür.
 */
uint32_t studio_estimate_memory_kb(const Studio *s);
uint64_t studio_edit_hash(const Studio *s);
bool studio_dirty(const Studio *s);
bool studio_new_project(Studio *s, const char *dir, const char *name);
bool studio_open_project(Studio *s, const char *path);
bool studio_check_placement(const Studio *s, int step);
bool studio_check_inspector(const Studio *s, int step, bool reload);
bool studio_check_history(const Studio *s, int step);
bool studio_check_project_flow(Studio *s, int step, char **args);
bool studio_check_project_reopen(Studio *s, int step, const char *bad_proj);
enum {
  STUDIO_GUARD_SCENE_STEPS = 42,
  STUDIO_GUARD_SETTINGS = 23,
  STUDIO_GUARD_BUNDLE = 11,
  STUDIO_GUARD_STEPS = 76
};
typedef enum {
  STUDIO_SAVE_OK = 0,
  STUDIO_SAVE_FAILED = 1,
  STUDIO_SAVE_ROLLBACK_FAILED = 2
} StudioSaveStatus;
StudioSaveStatus studio_save_bundle(const Studio *s, const char *scene_path);
/** Sahneyi ve bilinen eklerini geri alınabilir biçimde kaldırır. */
StudioSaveStatus studio_delete_bundle(Studio *s, const char *scene_path,
                                      const char *new_start, bool *leftovers);
/** Yüklenen proje sahnesinin editör seçimini kalıcı kimliklerle geri kurar. */
void studio_restore_selection(Studio *s, const char *scene_path);
bool studio_check_guard_reopen(Studio *s);
bool studio_check_guard(Studio *s, int step, char **args);
bool studio_check_preview(Studio *s, int step, const char *wav_path);
bool studio_check_diag(Studio *s, int step, const char *secret_token);
enum { STUDIO_ANIM_SAVE_STEPS = 22 };
/**
 * @brief Animasyon sekmesi düzenleme, silme ve yeniden açma akışını sınar.
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param reload Yeniden açma doğrulama kipinin etkin olup olmadığı.
 * @param before_png Silme öncesi ekran görüntüsü yolu; NULL ise yazılmaz.
 * @param after_png Silme sonrası ekran görüntüsü yolu; NULL ise yazılmaz.
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_anim(Studio *s, int step, bool reload, const char *before_png,
                       const char *after_png);
enum { STUDIO_SPRITE_ANIM_SAVE_STEPS = 24 };
/**
 * @brief Nesneye bağlı sprite animasyon UI, kalıcılık, sahne geçişi,
 * eksik/boş klip, biçim/atomik kayıt ve oyuncu eşliği akışlarını sınar.
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param mode Çalıştırma kipi (0=save/UI, 1=reopen, 2=switch/restart,
 * 3=missing, 4=empty, 5=format/atomic, 6=parity).
 * @param args Komut satırı argümanları.
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_sprite_anim(Studio *s, int step, int mode, char **args);
extern const SceneEffects studio_default_effects;
bool studio_anim_save(const MtEditorTimeline *tl, const char *scene_path);
int studio_anim_load(MtEditorTimeline *tl, const char *scene_path);
/**
 * @brief Animasyon kare kaynağı için göreli PNG yolunun güvenli olduğunu sınar.
 * @param path Denetlenecek proje içi göreli PNG yolu.
 * @return Yol güvenli bir göreli PNG yoluysa true, aksi halde false.
 */
bool studio_anim_path_valid(const char *path);
/**
 * @brief Animasyon kare kaynağı için göreli atlas yolunun güvenli olduğunu
 * sınar (.atlas veya .atlas.json).
 * @param path Denetlenecek proje içi göreli atlas yolu.
 * @return Yol güvenli bir göreli atlas yoluysa true, aksi halde false.
 */
bool studio_anim_atlas_path_valid(const char *path);
/**
 * @brief Atlas karesi kararlı kimliğinin biçimini ve uzunluğunu doğrular.
 * @param frame_id Denetlenecek kararlı kare kimliği.
 * @return Kimlik geçerliyse true, aksi halde false.
 */
bool studio_anim_frame_id_valid(const char *frame_id);
/**
 * @brief Sahnedeki nesneye bağlı animasyon klipleri koleksiyonunu temizler.
 * @param bank Temizlenecek klip koleksiyonu.
 */
void studio_anim_bank_clear(StudioAnimBank *bank);
void studio_anim_bank_free(StudioAnimBank *bank);
bool studio_anim_bank_copy(StudioAnimBank *dst, const StudioAnimBank *src);
void studio_anim_bank_move(StudioAnimBank *dst, StudioAnimBank *src);

/** @brief Verilen nesne için varsayılan kutu collider ayarlarını döndürür. */
StudioCollider studio_physics_collider_defaults(uint64_t node_id, MtVec2 scale);
/** @brief Eksik/geçersiz poligon köşelerini kutu boyutundan CCW dörtgene
 * başlatır. */
void studio_physics_collider_init_polygon(StudioCollider *c);
/** @brief Verilen köşe listesinin kesin dışbükey CCW poligon olup olmadığını
 * denetler. */
bool studio_polygon_is_convex(const MtVec2 *verts, int count);
/** @brief İki collider kaydını dolgu baytlarına dokunmadan alan bazında
 * karşılaştırır. */
bool studio_collider_equal(const StudioCollider *a, const StudioCollider *b);
/** @brief Fizik bankasının kararlı FNV-1a özetini üretir. */
uint64_t studio_physics_bank_hash(const StudioPhysicsBank *bank, uint64_t h);
/** @brief Çalışma anı düğüm ve fizik durumunu editör/oyuncu eşliği için
 * diske yazar (s->edit erişmez). */
bool studio_write_runtime_state(const Studio *s, int frames, const char *path);
/** @brief Computes the unified deterministic FNV-1a state digest for s. */
uint64_t studio_runtime_state_hash(const Studio *s);
/** @brief Fizik bankasındaki kayıtları bellek ayrımını koruyarak temizler. */
void studio_physics_bank_clear(StudioPhysicsBank *bank);
/** @brief Fizik bankasının dinamik belleğini serbest bırakır. */
void studio_physics_bank_free(StudioPhysicsBank *bank);
/** @brief Fizik bankasını derin kopyalar. */
bool studio_physics_bank_copy(StudioPhysicsBank *dst,
                              const StudioPhysicsBank *src);
/** @brief Fizik bankasını sahiplik devriyle taşır. */
void studio_physics_bank_move(StudioPhysicsBank *dst, StudioPhysicsBank *src);
/** @brief Nesne kimliğine göre collider kaydını bulur (yoksa NULL). */
StudioCollider *studio_physics_bank_find(StudioPhysicsBank *bank,
                                         uint64_t node_id);
/** @brief Salt okunur collider kaydı arar (yoksa NULL). */
const StudioCollider *
studio_physics_bank_find_const(const StudioPhysicsBank *bank, uint64_t node_id);
/** @brief Nesne için collider kaydını bulur veya varsayılanla oluşturur. */
StudioCollider *studio_physics_bank_get_or_add(StudioPhysicsBank *bank,
                                               uint64_t node_id, MtVec2 scale);
/** @brief Nesnenin collider kaydını bankadan kaldırır. */
bool studio_physics_bank_remove(StudioPhysicsBank *bank, uint64_t node_id);
/** @brief Fizik bankasını `<sahne>.physics` yan dosyasına atomik kaydeder. */
bool studio_physics_bank_save(const StudioPhysicsBank *bank,
                              const char *scene_path);
/** @brief `<sahne>.physics` yan dosyasını doğrular ve yükler (0 yok, 1
 * yüklendi, -1 hata). */
int studio_physics_bank_load(StudioPhysicsBank *bank, const char *scene_path);
/** @brief Oynatma önizlemesi veya oyuncu için fizik çalışma durumunu başlatır.
 */
void studio_physics_runtime_start(Studio *s);
/** @brief Fizik çalışma durumunu durdurur. */
void studio_physics_runtime_stop(Studio *s);
/** @brief Fizik çalışma durumu belleğini serbest bırakır. */
void studio_physics_runtime_free(Studio *s);
/** @brief Tek sabit adımda 2D fizik gövdelerini ilerletir ve çarpışmaları
 * çözer. */
void studio_physics_runtime_step(Studio *s, uint64_t step_ns);
/** @brief İki sahne nesnesinin collider veya sınır kutusu çakışmasını sınar. */
bool studio_physics_nodes_overlap(const Studio *s, const MtEditorNode *a,
                                  const MtEditorNode *b);
/** @brief Tuval üzerinde görünür collider sınırlarını ve tutamaçları çizer. */
void studio_colliders_draw(Studio *s, const MtEditorScene *scene);
/** @brief Tuval üzerinde seçili collider tutamaçlarını tıklama/sürükleme için
 * sınar. */
int studio_collider_hit_handle(const Studio *s, const MtEditorScene *scene,
                               MtVec2 mouse);
/** @brief Sürüklenen collider tutamacına göre boyut veya yarıçapı günceller. */
void studio_collider_drag_update(Studio *s, const MtEditorScene *scene,
                                 MtVec2 mouse, bool snap);
/** @brief Anahtar kare zaman çizelgesi bankasını temizler. */
void studio_timeline_bank_clear(StudioTimelineBank *bank);
/** @brief Anahtar kare zaman çizelgesi bankasını serbest bırakır. */
void studio_timeline_bank_free(StudioTimelineBank *bank);
/** @brief Anahtar kare zaman çizelgesi bankasını derin kopyalar. */
bool studio_timeline_bank_copy(StudioTimelineBank *dst,
                               const StudioTimelineBank *src);
/** @brief Anahtar kare zaman çizelgesi bankasını sahiplik devriyle taşır. */
void studio_timeline_bank_move(StudioTimelineBank *dst,
                               StudioTimelineBank *src);
/** @brief Nesne kimliğine göre zaman çizelgesini bulur (yoksa NULL). */
StudioNodeTimeline *studio_timeline_bank_find(StudioTimelineBank *bank,
                                              uint64_t node_id);
/** @brief Salt okunur nesne zaman çizelgesi arar (yoksa NULL). */
const StudioNodeTimeline *
studio_timeline_bank_find_const(const StudioTimelineBank *bank,
                                uint64_t node_id);
/** @brief Nesne için zaman çizelgesi bulur veya varsayılanla oluşturur. */
StudioNodeTimeline *studio_timeline_bank_get_or_add(StudioTimelineBank *bank,
                                                    uint64_t node_id);
/** @brief Nesnenin zaman çizelgesini bankadan kaldırır. */
bool studio_timeline_bank_remove(StudioTimelineBank *bank, uint64_t node_id);
/** @brief Kanalda verilen zaman damgasında anahtar kare ekler veya günceller.
 */
int studio_timeline_track_set_key(StudioKeyTrack *track, uint32_t time_ms,
                                  float value, StudioEaseKind ease);
/** @brief Kanaldan dizindeki anahtar kareyi siler. */
bool studio_timeline_track_remove_key(StudioKeyTrack *track, int index);
/** @brief Kanaldaki anahtar kareyi yeni zaman damgasına taşır. */
int studio_timeline_track_move_key(StudioKeyTrack *track, int index,
                                   uint32_t new_time_ms);
/** @brief Tek bir kanalın verilen zamandaki ara değerini hesaplar. */
bool studio_timeline_eval_track(const StudioKeyTrack *track,
                                StudioTrackProp prop, uint32_t time_ms,
                                float *out_value);
/** @brief Nesnenin anlık özellik değerini okur. */
float studio_timeline_read_node_prop(const MtEditorNode *node,
                                     StudioTrackProp prop);
/** @brief Nesne zaman çizelgesini verilen zamanda sahne nesnesine uygular. */
void studio_timeline_apply_node(const StudioNodeTimeline *nt, uint32_t time_ms,
                                MtEditorNode *node);
/** @brief Zaman çizelgesi bankasını `<sahne>.timeline` dosyasına atomik yazar.
 */
bool studio_timeline_bank_save(const StudioTimelineBank *bank,
                               const char *scene_path);
/** @brief Zaman çizelgesi ve olay işaretlerini `<sahne>.timeline` dosyasına
 * atomik yazar. */
bool studio_timeline_save_full(const StudioTimelineBank *bank,
                               const StudioAnimEventTrack *events,
                               const char *scene_path);
/** @brief `<sahne>.timeline` dosyasını doğrular ve yükler (0 yok, 1 yüklendi,
 * -1 hata). */
int studio_timeline_bank_load(StudioTimelineBank *bank, const char *scene_path);
/** @brief `<sahne>.timeline` dosyasından klipleri ve olay işaretlerini yükler
 * (0 yok, 1 yüklendi, -1 hata). */
int studio_timeline_load_full(StudioTimelineBank *bank,
                              StudioAnimEventTrack *events,
                              const char *scene_path);
/** @brief Oynatma önizlemesi veya oyuncu için zaman çizelgesi durumunu
 * başlatır. */
void studio_timeline_runtime_start(Studio *s);
/** @brief Zaman çizelgesi çalışma durumunu durdurur. */
void studio_timeline_runtime_stop(Studio *s);
/** @brief Zaman çizelgesi çalışma durumu belleğini serbest bırakır. */
void studio_timeline_runtime_free(Studio *s);
/** @brief Tek sabit adımda tüm zaman çizelgesi kliplerini ilerletir. */
void studio_timeline_runtime_step(Studio *s, uint64_t step_ns);
/** @brief Varsayılan ışıklandırma ve shader ayarlarını döndürür. */
StudioLightingState studio_lighting_defaults(void);
/** @brief Işıklandırma durumundaki ışıkları temizler ve varsayılana döner. */
void studio_lighting_clear(StudioLightingState *st);
/** @brief Işıklandırma durumunun dinamik belleğini serbest bırakır. */
void studio_lighting_free(StudioLightingState *st);
/** @brief Işıklandırma durumunu derin kopyalar. */
bool studio_lighting_copy(StudioLightingState *dst,
                          const StudioLightingState *src);
/** @brief Işıklandırma durumunu sahiplik devriyle taşır. */
void studio_lighting_move(StudioLightingState *dst, StudioLightingState *src);
/** @brief Yeni 2D ışık ekler ve dizinini döndürür (hata: -1). */
int studio_lighting_add(StudioLightingState *st, StudioLight light);
/** @brief Dizindeki 2D ışığı siler. */
bool studio_lighting_remove(StudioLightingState *st, int index);
/** @brief Işığın sahne üzerindeki güncel dünya konumunu çözer. */
MtVec2 studio_light_world_pos(const StudioLight *light,
                              const MtEditorScene *scene);
/** @brief Fizik collider'ları ve çarpışma karolarından gölge engelleri üretir.
 */
size_t studio_lighting_build_occluders(const Studio *s,
                                       const MtEditorScene *scene,
                                       MtOccluder2 *out, size_t cap);
/** @brief Dünya noktasındaki birleşik ışık, gölge ve shader rengini hesaplar.
 */
MtColor studio_lighting_sample_point(const Studio *s,
                                     const MtEditorScene *scene, MtVec2 point,
                                     const MtOccluder2 *occluders,
                                     size_t occ_count);
/** @brief Verilen RGB rengine aktif shader ön ayarını uygular. */
MtColor studio_shader_grade_color(MtColor in, StudioShaderPreset preset,
                                  float strength);
/** @brief Işıklandırma durumunu `<sahne>.lighting` dosyasına atomik yazar. */
bool studio_lighting_save(const StudioLightingState *st,
                          const char *scene_path);
/** @brief `<sahne>.lighting` dosyasını doğrular ve yükler (0 yok, 1 yüklendi,
 * -1 hata). */
int studio_lighting_load(StudioLightingState *st, const char *scene_path);
void studio_anim_runtime_free(Studio *s);
/**
 * @brief Verilen nesne kimliğine bağlı klibi değiştirilebilir olarak arar.
 * @param bank Aranacak klip koleksiyonu.
 * @param node_id Hedef nesne kimliği.
 * @return Bulunan klip işaretçisi; yoksa NULL.
 */
StudioAnimClip *studio_anim_bank_find(StudioAnimBank *bank, uint64_t node_id);
/**
 * @brief Verilen nesne kimliğine bağlı klibi salt okunur olarak arar.
 * @param bank Aranacak klip koleksiyonu.
 * @param node_id Hedef nesne kimliği.
 * @return Bulunan klip işaretçisi; yoksa NULL.
 */
const StudioAnimClip *studio_anim_bank_find_const(const StudioAnimBank *bank,
                                                  uint64_t node_id);
/**
 * @brief Nesne kimliği için mevcut klibi döndürür veya yeni boş klip açar.
 * @param bank Güncellenecek klip koleksiyonu.
 * @param node_id Sıfırdan farklı nesne kimliği.
 * @return Klip işaretçisi; geçersiz kimlik veya kapasite doluluğunda NULL.
 */
StudioAnimClip *studio_anim_bank_get_or_add(StudioAnimBank *bank,
                                            uint64_t node_id);
/**
 * @brief Klibin sonuna PNG kaynaklı yeni bir animasyon karesi ekler.
 * @param clip Güncellenecek klip.
 * @param png_path Güvenli göreli PNG dosya yolu.
 * @param duration_ns Pozitif kare süresi (nanosaniye).
 * @return Ekleme başarılıysa true, aksi halde false.
 */
bool studio_anim_clip_add_png(StudioAnimClip *clip, const char *png_path,
                              uint64_t duration_ns);
/**
 * @brief Klipteki belirtilen karenin PNG kaynağını günceller.
 * @param clip Güncellenecek klip.
 * @param index Güncellenecek kare dizini.
 * @param png_path Güvenli göreli PNG dosya yolu.
 * @return Güncelleme başarılıysa true, aksi halde false.
 */
bool studio_anim_clip_set_png(StudioAnimClip *clip, size_t index,
                              const char *png_path);
/**
 * @brief Klibin sonuna atlas kararlı kare kimliği kaynaklı yeni kare ekler.
 * @param clip Güncellenecek klip.
 * @param atlas_path Güvenli göreli atlas dosya yolu.
 * @param frame_id Kararlı kare kimliği.
 * @param duration_ns Pozitif kare süresi (nanosaniye).
 * @return Ekleme başarılıysa true, aksi halde false.
 */
bool studio_anim_clip_add_atlas(StudioAnimClip *clip, const char *atlas_path,
                                const char *frame_id, uint64_t duration_ns);
/**
 * @brief Klipteki belirtilen karenin atlas kaynağını ve kare kimliğini
 * günceller.
 * @param clip Güncellenecek klip.
 * @param index Güncellenecek kare dizini.
 * @param atlas_path Güvenli göreli atlas dosya yolu.
 * @param frame_id Kararlı kare kimliği.
 * @return Güncelleme başarılıysa true, aksi halde false.
 */
bool studio_anim_clip_set_atlas(StudioAnimClip *clip, size_t index,
                                const char *atlas_path, const char *frame_id);
/**
 * @brief Klipten belirtilen dizindeki kareyi siler; son kare silinirse klip boş
 * kalır.
 * @param clip Güncellenecek klip.
 * @param index Silinecek kare dizini.
 * @return Silme başarılıysa true, aksi halde false.
 */
bool studio_anim_clip_delete(StudioAnimClip *clip, size_t index);
/**
 * @brief Klipteki belirtilen kareyi komşu kareyle (-1 sol, +1 sağ) takas eder.
 * @param clip Güncellenecek klip.
 * @param index Taşınacak kare dizini.
 * @param delta Taşıma yönü (-1 veya +1).
 * @return Taşıma başarılıysa true, aksi halde false.
 */
bool studio_anim_clip_move(StudioAnimClip *clip, size_t index, int delta);
/**
 * @brief Zaman çizelgesi ve nesneye bağlı klipleri atomik olarak kaydeder.
 * Nesneye bağlı klip yoksa geriye uyumlu mathot-anim-v1, varsa mathot-anim-v2
 * yazar.
 * @param tl Eski zaman çizelgesi verisi.
 * @param bank Nesneye bağlı klip koleksiyonu (NULL olabilir).
 * @param scene_path Temel sahne dosya yolu (.anim son eki eklenir).
 * @return Kayıt başarılıysa true, aksi halde false.
 */
bool studio_anim_bank_save(const MtEditorTimeline *tl,
                           const StudioAnimBank *bank, const char *scene_path);
/**
 * @brief mathot-anim-v1 veya mathot-anim-v2 yan dosyasını doğrular ve yükler.
 * Hatada hedef yapıları değiştirmez.
 * @param tl Zaman çizelgesi çıktısı.
 * @param bank Nesneye bağlı klip çıktısı (NULL olabilir).
 * @param scene_path Temel sahne dosya yolu (.anim son eki eklenir).
 * @return 1 = yüklendi, 0 = dosya yok, -1 = bozuk/desteklenmeyen/güvensiz.
 */
int studio_anim_bank_load(MtEditorTimeline *tl, StudioAnimBank *bank,
                          const char *scene_path);
/**
 * @brief Oynatma önizlemesi veya oyuncu için tüm geçerli kliplerin çalışma
 * durumunu başlatır.
 * @param s Aktif stüdyo durumu.
 */
void studio_anim_runtime_start(Studio *s);
/**
 * @brief Etkin çalışma zamanı kliplerini ilk kareye ve sıfır zamana döndürür.
 * @param s Aktif stüdyo durumu.
 */
void studio_anim_runtime_reset(Studio *s);
/**
 * @brief Etkin çalışma zamanı kliplerini sabit adım süresiyle ilerletir.
 * @param s Aktif stüdyo durumu.
 * @param step_ns Sabit adım süresi (nanosaniye).
 */
void studio_anim_runtime_step(Studio *s, uint64_t step_ns);
/**
 * @brief Oynatma çıkışı için tüm çalışma zamanı animasyon durumlarını temizler.
 * @param s Aktif stüdyo durumu.
 */
void studio_anim_runtime_stop(Studio *s);
/**
 * @brief Çizim anında nesne için gösterilecek etkin PNG varlık yolunu döndürür.
 * @param s Aktif stüdyo durumu.
 * @param node Çizilecek sahne nesnesi.
 * @return Etkin göreli PNG yolu (animasyon yoksa nesnenin kendi varlık yolu).
 */
const char *studio_anim_node_asset(const Studio *s, const MtEditorNode *node);
/**
 * @brief Nesnenin etkin animasyon karesini (PNG veya atlas kimliği) çözümler.
 * @param s Aktif stüdyo durumu.
 * @param node Çizilecek sahne nesnesi.
 * @param out Çözümlenmiş çizim ve kaynak dikdörtgeni bilgisi.
 * @return Geçerli çizilebilir doku bulunduysa true, aksi halde false.
 */
bool studio_anim_resolve_node(const Studio *s, const MtEditorNode *node,
                              StudioAnimResolved *out);
/**
 * @brief Çalışma zamanı animasyon adımının izleme satırını biçimlendirir.
 * PNG karelerinde Faz 1 biçimini, atlas karelerinde kaynak dikdörtgenini yazar.
 * @param s Aktif stüdyo durumu.
 * @param frame Kare numarası.
 * @param rt İlgili klip çalışma zamanı kaydı.
 * @param out Çıktı satır tamponu.
 * @param cap Tampon kapasitesi.
 */
void studio_anim_format_trace_line(const Studio *s, int frame,
                                   const StudioAnimRuntime *rt, char *out,
                                   size_t cap);
/**
 * @brief Animasyon kare bağlamada kullanılacak etkin geçerli PNG varlık
 * dizinini bulur.
 * @param s Aktif stüdyo durumu.
 * @return s->media dizini (0..count-1) veya geçerli PNG yoksa -1.
 */
int studio_active_png_index(const Studio *s);
/**
 * @brief Yüklü tüm atlas kare dokularını GPU'dan bırakır ve atlas listesini
 * temizler.
 * @param s Aktif stüdyo durumu.
 */
void studio_atlases_clear(Studio *s);
/**
 * @brief Proje assets dizinindeki mathot-atlas-v1 dosyalarını yeniden yükler
 * ve kare dikdörtgenlerini GPU'ya keser.
 * @param s Aktif stüdyo durumu.
 */
void studio_atlases_reload(Studio *s);
/**
 * @brief Harici bir mathot-atlas-v1 dosyasını doğrular ve projeye atomik
 * olarak içe/yeniden içe aktarır.
 * @param s Aktif stüdyo durumu.
 * @param src_atlas_path İçe aktarılacak atlas dosya yolu.
 * @return Aktarım başarılıysa true, aksi halde mevcut dosyalar korunur.
 */
bool studio_atlas_import(Studio *s, const char *src_atlas_path);
/**
 * @brief Verilen göreli yola sahip yüklü atlası arar.
 * @param s Aktif stüdyo durumu.
 * @param atlas_path Proje içi göreli atlas yolu.
 * @return Atlas kaydı işaretçisi veya yoksa NULL.
 */
const StudioAtlas *studio_atlas_find(const Studio *s, const char *atlas_path);
/**
 * @brief Verilen atlas yolu ve kararlı kare kimliği için çözümlenmiş kareyi
 * arar.
 * @param s Aktif stüdyo durumu.
 * @param atlas_path Proje içi göreli atlas yolu.
 * @param frame_id Kararlı kare kimliği.
 * @return Kare kaydı işaretçisi; eksik veya bozuk atlasta NULL.
 */
const StudioAtlasFrame *studio_atlas_find_frame(const Studio *s,
                                                const char *atlas_path,
                                                const char *frame_id);
/**
 * @brief Animasyon sekmesinde kullanılacak etkin geçerli atlas dizinini
 * döndürür.
 * @param s Aktif stüdyo durumu.
 * @return s->atlases dizini veya geçerli atlas yoksa -1.
 */
int studio_active_atlas_index(const Studio *s);
/**
 * @brief Verilen atlas için seçili kare dizinini geçerli aralığa çeker.
 * @param s Aktif stüdyo durumu.
 * @param atlas_index Hedef atlas dizini.
 * @return Kare dizini veya geçersiz atlasta -1.
 */
int studio_active_atlas_frame_index(const Studio *s, int atlas_index);
/**
 * @brief Bir mathot-atlas-v1 JSON dosyasını ve kaynak PNG dikdörtgenlerini
 * GPU'ya yüklemeden doğrular.
 * @param atlas_file_path Diskteki atlas dosya yolu.
 * @param err_buf İsteğe bağlı hata mesajı tamponu (NULL olabilir).
 * @param err_cap Hata tamponu kapasitesi.
 * @return Dosya ve tüm kare dikdörtgenleri geçerliyse true.
 */
bool studio_atlas_validate_file(const char *atlas_file_path, char *err_buf,
                                size_t err_cap);
/**
 * @brief Proje içi PNG görselini ızgara ayarlarıyla atomik dilimleyip
 * mathot-atlas-v1 üretir; mevcut kare kimliklerini indeks sırasıyla korur.
 */
bool studio_atlas_slice_png(Studio *s, const char *rel_png, int cell_w,
                            int cell_h, int margin, int spacing, char *err_buf,
                            size_t err_cap);
bool studio_tiles_save(const TileSnap *t, const char *scene_path);
int studio_tiles_load(TileSnap *t, const char *scene_path);
enum {
  STUDIO_TILE_PALETTE_COUNT = 8,
  STUDIO_TILE_MODE_BRUSH = 0,
  STUDIO_TILE_MODE_FILL = 1,
  STUDIO_TILE_MODE_RECT = 2,
  STUDIO_TILE_MODE_PICK = 3
};
uint32_t studio_tile_palette_color(uint8_t id);
const char *studio_tile_palette_name(uint8_t id);
void studio_tiles_sync(Studio *s);
bool studio_fx_save(const SceneEffects *fx, const char *scene_path);
int studio_fx_load(SceneEffects *fx, const char *scene_path);
bool studio_rules_save(const StudioRule *rules, int count,
                       const char *scene_path);
int studio_rules_load(StudioRule *rules, int cap, const char *scene_path,
                      int *out_count);
/** @brief Converts a StudioRule into the canonical MtRuleEntry model. */
void studio_rule_to_entry(const StudioRule *rule, MtRuleEntry *out);
/** @brief Converts a canonical MtRuleEntry into a StudioRule. */
void studio_rule_from_entry(const MtRuleEntry *entry, StudioRule *out);
/** @brief Validates and appends a unified MtRuleEntry to Studio rules. */
bool studio_add_unified_rule(Studio *s, const MtRuleEntry *entry);
bool studio_resolve_scene_path(const Studio *s, const char *payload, char *out,
                               size_t cap);
bool studio_check_tiles(Studio *s, int step, bool reload);
bool studio_check_fx(Studio *s, int step, bool reload);
/* Editör testleri SDL olaylarını bir sonraki kareye gönderir. */
bool studio_test_key(SDL_Keycode code);
/** @brief Kabul testindeki güncel editör karesini PNG olarak yazar. */
bool studio_test_capture_png(Studio *s, const char *path);
bool studio_test_drag(MtVec2 start, MtVec2 end, Uint8 key);
bool studio_test_click_at(MtVec2 point);
bool studio_test_hit(const Studio *s, Action action, int index, MtVec2 *out);
/**
 * @brief Finds a disabled hit record matching action and index.
 * @param s Active Studio context.
 * @param action Target action enum.
 * @param index Target action index.
 * @param out Optional output center in window logical coordinates.
 * @return True if a matching disabled control was drawn in the last frame.
 */
bool studio_test_hit_disabled(const Studio *s, Action action, int index,
                              MtVec2 *out);
bool studio_test_click(const Studio *s, Action action, int index);
bool studio_test_edit(const Studio *s, Action action, int index,
                      const char *text);
bool studio_test_world_point(const Studio *s, MtVec2 world, MtVec2 *out);
/**
 * @brief Kural sekmesi ekleme/düzenleme/sıralama/geri alma/tanı akışını,
 *        tüm kural satırı etiketlerinin kırpılmamasını (`ui_clipped_count ==
 * 0`) ve tıklama alanı çakışmasızlığını doğrular (#138, #154).
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param wav_path İçe aktarılacak test WAV dosyası yolu.
 * @param compact Kompakt (`960x660`) pencere kipi bayrağı.
 * @param shot_png İsteğe bağlı Rules sekmesi ekran görüntüsü yolu (veya NULL).
 * @return Adım başarılıysa `true`.
 */
bool studio_check_rules(Studio *s, int step, const char *wav_path, bool compact,
                        const char *shot_png);
bool studio_check_persist(Studio *s, int step, char **args, bool reload);
enum { NOCODE_FRAMES = 60, NOCODE_PACED_FRAMES = 40 };
typedef struct {
  bool play_only, slow, paced;
  int first_frame, frame_count;
  float max_x;
} NocodeTest;

bool studio_check_nocode(Studio *s, int step, char **args, NocodeTest *test);
void studio_trace_frame(const Studio *s);
uint64_t studio_test_frame_duration(int frame);
bool studio_autosave_write(const Studio *s);
bool studio_autosave_exists(const char *scene_path);
bool studio_autosave_apply(Studio *s);
void studio_autosave_discard(Studio *s);
bool studio_check_recovery(Studio *s, int step, char **args, int mode);
bool studio_check_perf(Studio *s, int step, const char *proj_dir, int count);
void studio_apply_layout(Studio *s);
/**
 * @brief Set the Studio UI scale factor (sanitized to [1.0, 2.0]) and
 * recompute resolved metrics and shell panel layout.
 * @param s Active Studio context.
 * @param ui_scale Desired scale factor (1.0, 1.25, 1.5, 2.0).
 */
void studio_set_ui_scale(Studio *s, float ui_scale);
/**
 * @brief Return the active resolved StudioMetrics for a Studio context.
 * @param s Active Studio context (NULL falls back to default 100% metrics).
 * @return Read-only pointer to resolved StudioMetrics.
 */
const StudioMetrics *studio_metrics_current(const Studio *s);
/**
 * @brief Content Drawer sol kategori ve klasör sütununun güvenli genişliğini
 *        döndürür.
 * @param bottom_w Alt panelin toplam genişliği (piksel).
 * @return Sabit etiketleri kırpmadan sığdıran sol sütun genişliği (piksel).
 */
float studio_drawer_nav_width(float bottom_w);
/**
 * @brief Aktif ayırıcı sürüklemesi için geçerli en küçük ve en büyük panel
 *        ölçü sınırlarını hesaplar.
 * @param s Aktif stüdyo durumu.
 * @param split Ayırıcı kimliği (1=Outliner, 2=Inspector, 3=Alt panel).
 * @param out_min Hesaplanan en küçük boyut çıktısı (NULL olabilir).
 * @param out_max Hesaplanan en büyük boyut çıktısı (NULL olabilir).
 */
void studio_layout_drag_bounds(const Studio *s, int split, float *out_min,
                               float *out_max);
/**
 * @brief Verilen ayırıcının görünür sınır çizgisini hesaplar.
 * @param s Aktif stüdyo durumu.
 * @param split Ayırıcı kimliği (1=Outliner, 2=Inspector, 3=Alt panel).
 * @param out Çıktı dikdörtgeni.
 * @return Ayırıcı görünürse true, gizli veya geçersizse false.
 */
bool studio_splitter_rect(const Studio *s, int split, MtRect *out);
int studio_splitter_hit(const Studio *s, MtVec2 pt);
void studio_layout_reset(Studio *s);
bool studio_layout_save(const Studio *s, const char *path);
int studio_layout_load(Studio *s, const char *path);
bool studio_check_layout(Studio *s, int step, const char *cfg_path, int mode);
/**
 * @brief #160 kapsamındaki gerçek SDL panel ayırıcısı, min/max, odak/geçmiş
 *        korunumu, Console, corrupt/NaN, küçültme/geri yükleme ve Content
 *        Drawer dahili/kullanıcı varlık filtresi regresyonlarını çalıştırır.
 * @param s Aktif stüdyo durumu.
 * @param step Çalıştırılacak kare adımı.
 * @param compact 960x660 kompakt kip ise true.
 * @param args Argüman dizisi: [cfg, proj_dir, png, wav, shot_png].
 * @return Adım başarıyla tamamlandıysa true.
 */
bool studio_check_panels_160(Studio *s, int step, bool compact, char **args);
/**
 * @brief #161 kapsamındaki Marquee/Shift+Click, grup Move gizmo,
 *        parent-child, kilitli/gizli, atomik undo/redo, 6 görünür ALIGN_NODES
 *        düğmesi, Inspector ZORDER_NODE, Outliner ZORDER_OUTLINER, min ayırıcı
 *        ve mathot-player Z-Order eşlik testlerini çalıştırır.
 * @param s Aktif stüdyo durumu.
 * @param step Çalıştırılacak kare adımı.
 * @param compact 960x660 kompakt kip ise true.
 * @param mode 0=tam test, 1=yeni süreç reopen, 2=oyuncu eşlik sahnesi kaydet.
 * @param args Argüman dizisi.
 * @return Adım başarıyla tamamlandıysa true.
 */
bool studio_check_zorder_align(Studio *s, int step, bool compact, int mode,
                               char **args);
int studio_keyboard_frames(void);
bool studio_check_keyboard(Studio *s, int frame, const char *project,
                           bool reopen);
bool studio_check_controls(Studio *s, const char *project);
bool studio_check_dpi(Studio *s, int step);
bool studio_check_a11y(Studio *s, int step, const char *proj_dir, int scale);
bool studio_check_shelf(Studio *s, int step, int scale, char **args);
bool studio_is_selected(const Studio *s, uint64_t id);
bool studio_is_locked(const Studio *s, uint64_t id);
bool studio_reserve_ids(uint64_t **ids, size_t *capacity, size_t needed);
void studio_set_locked(Studio *s, uint64_t id, bool locked);
/**
 * @brief Outliner ağacında bir üst nesnenin daraltılmış olup olmadığını
 * döndürür.
 * @param s Aktif stüdyo durumu.
 * @param id Sorgulanan üst nesne kimliği.
 * @return Nesnenin alt dalları daraltılmışsa true, aksi halde false.
 */
bool studio_tree_is_collapsed(const Studio *s, uint64_t id);
/**
 * @brief Outliner ağacında bir üst nesnenin daraltma durumunu değiştirir.
 * @param s Aktif stüdyo durumu.
 * @param id Durumu değiştirilecek üst nesne kimliği.
 */
void studio_tree_toggle_collapse(Studio *s, uint64_t id);
void studio_sel_clear(Studio *s);
void studio_sel_toggle(Studio *s, uint64_t id);
int studio_sel_box(Studio *s, MtRect screen_box, bool additive);
/**
 * @brief Çoklu seçimdeki görünür ve kilitsiz (hizalanabilir/taşınabilir)
 *        nesne sayısını döndürür.
 * @param s Aktif stüdyo durumu.
 * @return Etkin çoklu seçimdeki taşınabilir nesne sayısı.
 */
int studio_selected_movable_count(const Studio *s);
bool studio_align_selected(Studio *s, int mode);
bool studio_move_selected(Studio *s, MtVec2 delta);
/**
 * @brief Seçili nesne veya çoklu seçim için verilen Z-Order işleminin gerçek
 *        sıra değişikliği üretip üretmeyeceğini denetler.
 * @param s Aktif stüdyo durumu.
 * @param op Z-Order işlem türü.
 * @return Sıra değiştirilebilirse true, oynatma/kilit/sınırda no-op ise false.
 */
bool studio_can_reorder_selected(const Studio *s, StudioZOrderOp op);
/**
 * @brief Seçili nesne veya çoklu seçimin gerçek sahne çizim dizisindeki
 *        sırasını atomik geçmiş kaydıyla değiştirir ve kimlik tabanlı seçimi
 *        korur.
 * @param s Aktif stüdyo durumu.
 * @param op Z-Order işlem türü.
 * @return Gerçek sıra değişikliği uygulanıp geçmişe yazıldıysa true.
 */
bool studio_reorder_selected(Studio *s, StudioZOrderOp op);
bool studio_check_multi(Studio *s, int step, const char *proj_dir, bool reload);
bool studio_prefab_save(const StudioPrefab *pf, const char *path);
bool studio_prefab_load(StudioPrefab *pf, const char *path);
bool studio_prefab_refs_save(const StudioPrefabRef *refs, int count,
                             const char *scene_path);
int studio_prefab_refs_load(Studio *s, const char *scene_path);
StudioPrefabRef *studio_prefab_ref_find(Studio *s, uint64_t node_id);
const StudioPrefabRef *studio_prefab_ref_find_const(const Studio *s,
                                                    uint64_t node_id);
typedef void (*StudioPrefabDiagFn)(Studio *s, uint64_t node_id,
                                   const char *message);
int studio_prefab_sync_scene_diag(Studio *s, MtEditorScene *scene,
                                  const StudioPrefabRef *refs, int ref_count,
                                  StudioPrefabDiagFn on_diag);
int studio_prefab_sync_scene(Studio *s, MtEditorScene *scene);
bool studio_prefab_sync_from_file(Studio *s, MtEditorScene *scene,
                                  const char *scene_path);
int studio_prefab_sync(Studio *s);
bool studio_prefab_instantiate(Studio *s, const char *rel_path,
                               MtVec2 world_pos, uint64_t *out_node_id);
bool studio_check_prefab(Studio *s, int step, const char *proj_dir,
                         bool verify);
bool studio_layers_save(const Studio *s, const char *scene_path);
int studio_layers_load(Studio *s, const char *scene_path);
bool studio_node_layer_locked(const Studio *s, uint64_t node_id);
/** @brief Nesne kimliği için katman/etiket meta kaydını O(1)/O(log N) bulur. */
const StudioNodeMeta *studio_node_meta_find_const(const Studio *s,
                                                  uint64_t node_id);
/** @brief Nesnenin bağlı katmanının görünür olup olmadığını döndürür. */
bool studio_node_layer_visible(const Studio *s, uint64_t node_id);
/** @brief Nesnenin ad/tag:/layer:/locked: sorgusu ve katman süzgecine uyup
 * uymadığını sınar. */
bool studio_node_matches_query(const Studio *s, const MtEditorNode *n,
                               const char *query, int layer_filter);
/** @brief Nesnenin katman ve etiket meta kaydını sıralı biçimde ekler veya
 * günceller. */
bool studio_node_meta_set(Studio *s, uint64_t node_id, int layer_index,
                          const char *tag);
void studio_layer_solo(Studio *s, int layer_index);
int studio_search_nodes(const Studio *s, const char *name_q, const char *tag_q,
                        uint64_t *out_ids, int cap);
uint64_t studio_pick_overlap_next(Studio *s, MtVec2 world_pos);
bool studio_check_layers(Studio *s, int step, const char *proj_dir,
                         bool reload);
bool studio_check_camera(Studio *s, int step);
bool studio_check_rule_debug(Studio *s, int step);
bool studio_check_audio_groups(Studio *s, int step, const char *wav_path);
bool studio_check_i18n_ui(Studio *s, int step);
bool studio_check_map_perf(Studio *s, int step);
bool studio_sim_step(MtEditorApp *a, uint64_t step_ns, int dx, int dy);
bool studio_project_step(Studio *s, uint64_t step_ns, int dx, int dy);
/** Geçen süreyi (ns) sabit adımlarla işler. Kalan süre sonraki kareye taşınır.
 */
bool studio_project_advance(Studio *s, uint64_t elapsed_ns, int dx, int dy);
void studio_step_rules(Studio *s, uint64_t step_ns, int dx, int dy);
/** @brief Çalışma anı kural değişkenini okur (yoksa 0). */
int64_t studio_var_get(const Studio *s, const char *name);
/** @brief Çalışma anı kural değişkenini atar veya oluşturur. */
bool studio_var_set(Studio *s, const char *name, int64_t value);
/** @brief Çalışma anı kural değişkenine delta ekler ve yeni değeri döndürür. */
int64_t studio_var_add(Studio *s, const char *name, int64_t delta);
bool studio_collides_solid(const MtEditorApp *a, MtVec2 center, MtVec2 scale);
bool studio_draw_scene_only(Studio *s, MtEditorScene *scene, MtRect area);
bool studio_export_game(Studio *s, const char *out_dir);
bool studio_pack_project_pak(const char *proj_dir, const char *pak_path);
bool studio_check_export_game(Studio *s, int step, char **args);
bool studio_check_tree_search(Studio *s, int step);
bool studio_check_multi_scene(Studio *s, int step, char **args, bool reload);
bool studio_check_asset_search(Studio *s, int step, char **args);
bool studio_check_duplicate(Studio *s, int step, char **args, bool reload);
bool studio_check_reorder(Studio *s, int step, char **args, bool reload);
bool studio_check_quick_keys(Studio *s, int step, char **args, bool reload);
bool studio_check_rebind(Studio *s, int step, char **args, bool reload);
bool studio_check_multi_ops(Studio *s, int step, char **args, bool reload);
bool studio_check_marquee_align(Studio *s, int step, char **args, bool reload);
bool studio_check_lock_node(Studio *s, int step, char **args, bool reload);
bool studio_check_perf_hud(Studio *s, int step);
bool studio_check_rule_trace_ui(Studio *s, int step);
bool studio_check_prefab_ui(Studio *s, int step, char **args, bool reload);
bool studio_check_overlap_pick(Studio *s, int step);
bool studio_check_grid_step(Studio *s, int step);
/**
 * @brief Kabuk menü, panel, günlük ve oynatma akışını sınar.
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param compact Kompakt pencere modunun etkin olup olmadığı.
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_shell(Studio *s, int step, bool compact);
/**
 * @brief Verifies Obsidian Dark theme tokens, unified metrics, action groups,
 *        scoped Inspector, 5-tab Drawer, Vars/HUD panels, and D17.11 labels.
 * @param s Active Studio context.
 * @param step Current test frame step.
 * @param compact True for 960x660 compact window mode.
 * @param shots_dir Optional directory for real PNG screenshot verification.
 * @return True if the step succeeded.
 */
bool studio_check_theme(Studio *s, int step, bool compact,
                        const char *shots_dir);
/**
 * @brief Content Drawer kategori/klasör ağacı, arama, çok satırlı kart
 * sürükle-bırak, Animations/Atlas ve Console sekmesi ile ekran görüntüsü
 * üretimini sınar (#150 Adım 3).
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param compact Kompakt pencere modunun etkin olup olmadığı.
 * @param args Komut satırı argümanları (proje, png, wav ve opsiyonel PNG
 *             ekran görüntüsü yolları).
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_drawer(Studio *s, int step, bool compact, char **args);
/**
 * @brief Editör seçim, çoğaltma, silme, koruma, Snap/ızgara, çoklu göreli
 * taşıma, üst/çocuk, geri alma/yineleme ve yeniden açma akışını sınar (#151).
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param compact Kompakt pencere modunun etkin olup olmadığı.
 * @param args Test argümanları (proje dizini ve isteğe bağlı PNG yolu).
 * @param reload Yeniden açma doğrulama modunun etkin olup olmadığı.
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_ergonomy(Studio *s, int step, bool compact, char **args,
                           bool reload);
/**
 * @brief 2D dönüşüm gizmosu (W/E/R, Snap, eksen/köşe, undo/redo, iptal/no-op,
 * kilit/katman/araç/Shift/Alt öncelikleri, parent/prefab) ve Camera Bounds
 * kabul testini yürütür (#159).
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param compact Kompakt pencere modunun etkin olup olmadığı.
 * @param args Test argümanları (proje dizini ve isteğe bağlı PNG yolu).
 * @param reload Yeniden açma doğrulama modunun etkin olup olmadığı.
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_gizmo(Studio *s, int step, bool compact, char **args,
                        bool reload);
/**
 * @brief Tek boş projeden yeni sahne, PNG ve Atlas animasyonu, WAV/kural,
 * yeniden açma, File/Tools Package Game dışa aktarma, sabit adım eşliği ve
 * eksik kaynak/başarısız kayıt korumalarını uçtan uca sınar (#152).
 * @param s Aktif stüdyo durumu.
 * @param step Mevcut test karesi adımı.
 * @param mode Test kipi (0=kurulum, 1=yeniden aç+paketle, 2=editör eşlik,
 *             3=eksik kaynak tanısı, 4=başarısız kayıt koruması).
 * @param compact Kompakt pencere modunun etkin olup olmadığı.
 * @param args Kip argüman dizisi.
 * @return Adım başarılıysa true, aksi halde false.
 */
bool studio_check_delivery(Studio *s, int step, int mode, bool compact,
                           char **args);
/**
 * @brief #155 çok nesneli ve çok animasyonlu 2D performans test fixture
 *        projesini diske oluşturur (yalnız test-only kurulum).
 * @param s Aktif stüdyo durumu.
 * @param proj_dir Oluşturulacak geçici proje dizini.
 * @return Kurulum ve atomik kayıt başarılıysa true, aksi halde false.
 */
bool studio_build_frame_perf_fixture(Studio *s, const char *proj_dir);
/**
 * @brief Editör veya bağımsız oyuncuda ısınma sonrası 120 sabit kare boyunca
 *        aşama sürelerini, draw çağrısı sayısını ve tahsis dağılımını ölçer
 *        (#155).
 * @param s Yüklü proje içeren stüdyo durumu.
 * @param draw_editor Editör çizim işlevi, oyuncuda NULL.
 * @param play_mode Oynatma kipinde simülasyon/animasyon ilerletilecekse true.
 * @param shot_png İsteğe bağlı son kare PNG ekran görüntüsü yolu (NULL
 * olabilir).
 * @return Ölçüm ve kaynak kararlılığı başarılıysa true, aksi halde false.
 */
bool studio_run_frame_perf(Studio *s, bool (*draw_editor)(Studio *),
                           bool play_mode, const char *shot_png);
/**
 * @brief Stüdyo örneğinin sahip olduğu etkin GPU doku sayısını hesaplar.
 * @param s Aktif stüdyo durumu.
 * @return Canlı GPU doku sayısı.
 */
uint64_t studio_count_live_textures(const Studio *s);
/**
 * @brief studio_unload sonrası beklenen doku bırakma ömrünü doğrular ve yazar.
 * @param r Etkin çizici.
 * @param expected_released En az bırakılması gereken doku sayısı.
 * @return Tüm beklenen dokular serbest bırakıldıysa true, aksi halde false.
 */
bool studio_log_frame_perf_lifetime(MtRenderer *r, uint64_t expected_released);
/** @brief Çarpışma/prefab uçtan uca testinin toplam kare sayısını döndürür. */
int studio_collider_prefab_frames(int mode);
/** @brief Poligon collider, katman/maske eşliği ve prefab yeniden aktarım
 * testini yürütür. */
bool studio_check_collider_prefab(Studio *s, int frame, const char *project,
                                  int mode, const char *state_out);
/** @brief 2D çizim, tam piksel kamera titreşimi ve çizim bütçesi testini
 * yürütür. */
bool studio_check_render2d(Studio *s, const char *project_dir);
/** @brief Harita katman eşliği, engel silince A* yenileme, kamera sınır
 * geçişi ve büyük harita bellek/yükleme testini yürütür. */
bool studio_check_map_world(Studio *s, bool reopen, char **args);
/** @brief Büyük harita (32..512) bellek, kırpma ve disk yükleme süresini
 * ölçer. */
bool studio_measure_large_map(const char *tmp_dir);
/** @brief Animasyon tek-tetikleme olayları, eğri yeniden açma ve aynı kare
 * kamera/parçacık senkronizasyon testini yürütür. */
bool studio_check_anim_adv(Studio *s, bool reopen, char **args);
/** @brief Aygıtsız ses karışımı, solo susturma, hareketli stereo konum ve
 * sahne kapanınca ses bırakma testini yürütür. */
bool studio_check_audio_adv(Studio *s, bool reopen, char **args);
/** @brief Tuş yeniden atama kalıcılığı, fare-klavye odak geçişi, dar ekran
 * UTF-8 sarma ve renksiz menü erişilebilirliği testini yürütür. */
bool studio_check_input_ui_adv(Studio *s, bool reopen, char **args);
bool studio_check_gamepad(Studio *s, const char *prefix, const uint32_t ids[3]);
/** @brief Klavyeyle Diagnostics odaklama, seçme, atlama ve düzenlemeye dönüş
 * testinin toplam kare sayısını döndürür. */
int studio_diag_kb_frames(void);
/** @brief Hata konumundan düzenlemeye klavyeyle dönüş kabul testini yürütür
 * (12.08). */
bool studio_check_diag_kb(Studio *s, int frame, const char *project,
                          bool reopen, const char *shots);

#endif
