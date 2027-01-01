#ifndef MATHOT_SDK2D_H
#define MATHOT_SDK2D_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Mathot C23 sıcak yeniden yükleme (hot-reload) ABI sürümü. */
enum { MT_SDK2D_ABI_V1 = 1, MT_SDK2D_ABI_V2 = 2 };

/** @brief Yansıtılan oyun durumu alanının değer türü. */
typedef enum {
  MT_SDK_FIELD_NONE = 0,
  MT_SDK_FIELD_I32 = 1,
  MT_SDK_FIELD_U32 = 2,
  MT_SDK_FIELD_F32 = 3,
  MT_SDK_FIELD_BOOL = 4
} MtSdkFieldType;

/** @brief Oyun durumu yapısındaki tek bir yansıtılan alan. */
typedef struct {
  const char *name;
  uint32_t type;
  uint32_t offset;
  uint32_t size;
} MtSdkFieldDesc;

/** @brief Oyun modülünün yansıtılan durum şeması. */
typedef struct {
  const MtSdkFieldDesc *fields;
  size_t field_count;
  void *state;
  size_t state_size;
} MtSdkStateSchema;

/** @brief Yansıtılan alan okuma/yazma değeri. */
typedef struct {
  uint32_t type;
  union {
    int32_t i32;
    uint32_t u32;
    float f32;
    bool b;
  } as;
} MtSdkFieldValue;

#define MT_SDK_FIELD_TYPE_OF(expr)                                             \
  _Generic((expr),                                                             \
      bool: MT_SDK_FIELD_BOOL,                                                 \
      int: MT_SDK_FIELD_I32,                                                   \
      long: MT_SDK_FIELD_I32,                                                  \
      unsigned int: MT_SDK_FIELD_U32,                                          \
      unsigned long: MT_SDK_FIELD_U32,                                         \
      float: MT_SDK_FIELD_F32,                                                 \
      default: MT_SDK_FIELD_NONE)

/** @brief Oyun durumu yapısındaki bir alanı şema tablosuna aktarır. */
#define MT_EXPORT_FIELD(S, field)                                              \
  {                                                                            \
    .name = #field, .type = MT_SDK_FIELD_TYPE_OF(((S *)0)->field),             \
    .offset = (uint32_t)offsetof(S, field),                                    \
    .size = (uint32_t)sizeof(((S *)0)->field)                                  \
  }

/** @brief SDK ile oyun modülü arasında taşınan 2D vektör. */
typedef struct {
  float x;
  float y;
} MtSdkVec2;

/**
 * @brief Harici C23 oyun modüllerine sağlanan saf 2D çalışma zamanı SDK
 * köprüsü. Hiçbir iç editör başlığı gerektirmez.
 */
typedef struct MtSdk2D MtSdk2D;

struct MtSdk2D {
  int abi_version;
  void *host_priv;

  /* Nesne / Sahne API */
  size_t (*node_count)(const MtSdk2D *sdk);
  uint64_t (*node_id_at)(const MtSdk2D *sdk, size_t index);
  uint64_t (*node_find)(const MtSdk2D *sdk, const char *name);
  MtSdkVec2 (*node_get_pos)(const MtSdk2D *sdk, uint64_t id);
  bool (*node_set_pos)(MtSdk2D *sdk, uint64_t id, MtSdkVec2 pos);
  MtSdkVec2 (*node_get_scale)(const MtSdk2D *sdk, uint64_t id);
  bool (*node_set_scale)(MtSdk2D *sdk, uint64_t id, MtSdkVec2 scale);
  float (*node_get_rot)(const MtSdk2D *sdk, uint64_t id);
  bool (*node_set_rot)(MtSdk2D *sdk, uint64_t id, float radians);
  bool (*node_set_visible)(MtSdk2D *sdk, uint64_t id, bool visible);

  /* Girdi API */
  bool (*input_held)(const MtSdk2D *sdk, const char *action);
  bool (*input_pressed)(const MtSdk2D *sdk, const char *action);
  bool (*input_released)(const MtSdk2D *sdk, const char *action);
  MtSdkVec2 (*input_axis2d)(const MtSdk2D *sdk, const char *neg_x,
                            const char *pos_x, const char *neg_y,
                            const char *pos_y);

  /* Harita ve A* Navigasyon API */
  bool (*tile_is_solid)(const MtSdk2D *sdk, float world_x, float world_y);
  bool (*nav_step_towards)(MtSdk2D *sdk, uint64_t agent_id, uint64_t target_id,
                           float speed, float dt);

  /* Kamera, Parçacık, Ses, FSM, UI, Skor, Sahne ve Günlük */
  void (*camera_shake)(MtSdk2D *sdk, float trauma);
  void (*camera_follow)(MtSdk2D *sdk, uint64_t node_id);
  void (*particles_burst)(MtSdk2D *sdk, int emitter_idx, int count);
  bool (*audio_cue)(MtSdk2D *sdk, const char *event_name, MtSdkVec2 pos,
                    bool spatial);
  bool (*fsm_trigger)(MtSdk2D *sdk, uint32_t node_id, const char *event_name);
  const char *(*fsm_state)(const MtSdk2D *sdk, uint32_t node_id);
  bool (*ui_set_text)(MtSdk2D *sdk, const char *widget_name, const char *text);
  bool (*ui_set_value)(MtSdk2D *sdk, const char *widget_name, float value);
  void (*score_add)(MtSdk2D *sdk, int64_t delta);
  int64_t (*score_get)(const MtSdk2D *sdk);
  bool (*switch_scene)(MtSdk2D *sdk, const char *scene_name);
  void (*log_info)(MtSdk2D *sdk, const char *message);

  /* ABI v2: host-supported SDK level. */
  uint32_t host_abi_version;

  /* Typed variable store helpers (appended after host_abi_version). */
  uint64_t (*var_find)(const MtSdk2D *sdk, const char *name);
  bool (*var_set_bool)(MtSdk2D *sdk, uint64_t var_id, bool value);
  bool (*var_set_i64)(MtSdk2D *sdk, uint64_t var_id, int64_t value);
  bool (*var_set_f32)(MtSdk2D *sdk, uint64_t var_id, float value);
  bool (*var_set_str)(MtSdk2D *sdk, uint64_t var_id, const char *value);
  bool (*var_get_bool)(const MtSdk2D *sdk, uint64_t var_id, bool *out);
  bool (*var_get_i64)(const MtSdk2D *sdk, uint64_t var_id, int64_t *out);
  bool (*var_get_f32)(const MtSdk2D *sdk, uint64_t var_id, float *out);
};

/** @brief Her dinamik C23 oyun modülünün dışa açması gereken ABI tablosu. */
typedef struct {
  int abi_version;
  bool (*on_init)(void *user_ctx);
  void (*on_step)(void *user_ctx, float dt);
  size_t (*on_save_state)(void *user_ctx, void *buf, size_t cap);
  bool (*on_restore_state)(void *user_ctx, const void *buf, size_t len);
  /* ABI v2: isteğe bağlı yansıtılan durum şeması. */
  const MtSdkStateSchema *(*state_schema)(void *user_ctx);
} MtHotModuleApi;

#ifdef __cplusplus
}
#endif

#endif
