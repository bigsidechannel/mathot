#ifndef MATHOT_BEHAVIOR_H
#define MATHOT_BEHAVIOR_H

#include <mathot/ai_physics2.h>
#include <mathot/log.h>
#include <stddef.h>
#include <stdint.h>

/** @file behavior.h
 * @brief Sabit kapasiteli, dinamik bellek ayırmayan yapay zekâ davranış ağacı
 * (Behavior Tree: Leaf, Sequence, Selector, Inverter).
 */

/** @brief Bir davranış ağacındaki en fazla düğüm sayısı. */
#define MT_BT_MAX_NODES 64U

/** @brief Bir bileşik düğümün en fazla alt düğüm sayısı. */
#define MT_BT_MAX_CHILDREN 8U

/** @brief Davranış ağacı düğüm türü. */
typedef enum {
  MT_BT_LEAF = 0,     /**< Yaprak görev/koşul işlevi. */
  MT_BT_SEQUENCE = 1, /**< Tüm alt düğümler başarılı olmalı (AND). */
  MT_BT_SELECTOR = 2, /**< İlk başarılı alt düğümde durur (OR). */
  MT_BT_INVERTER = 3  /**< İlk alt düğümün Success/Failure sonucunu çevirir. */
} MtBtNodeKind;

/** @brief Yaprak düğüm yürütme geri çağrı işlevi. */
typedef MtBtStatus (*MtBtLeafFn)(void *blackboard);

/** @brief Davranış ağacındaki tekil düğüm. */
typedef struct {
  MtBtNodeKind kind;    /**< Düğüm türü. */
  MtBtLeafFn leaf_fn;   /**< Yaprak işlevi (yalnızca MT_BT_LEAF için). */
  uint16_t child_count; /**< Bağlı alt düğüm sayısı. */
  /** Alt düğüm indisleri. */
  uint16_t children[MT_BT_MAX_CHILDREN];
} MtBtNode;

/** @brief Sabit kapasiteli deterministik davranış ağacı. */
typedef struct {
  /** Düğüm deposu. */
  MtBtNode nodes[MT_BT_MAX_NODES];
  uint16_t node_count; /**< Eklenmiş düğüm sayısı. */
  uint16_t root_index; /**< Kök düğüm indisi. */
} MtBtTree;

/** @brief Üst-alt düğüm bağlama girdisi. */
typedef struct {
  uint16_t parent_id; /**< Bileşik üst düğüm indisi. */
  uint16_t child_id;  /**< Eklenecek alt düğüm indisi. */
} MtBtLinkSpec;

/**
 * @brief Davranış ağacını boş durumda başlatır.
 * @param tree Başlatılacak ağaç. NULL ise etkisizdir.
 */
void mt_bt_init(MtBtTree *tree);

/**
 * @brief Ağaca yeni bir yaprak düğüm ekler.
 * @param tree Etkin ağaç.
 * @param fn Yaprak yürütme işlevi (NULL olamaz).
 * @param out_id Oluşturulan düğümün indisi.
 * @return MT_SUCCESS, geçersiz girdide MT_ERROR_INVALID_ARGUMENT veya ağaç
 * doluysa MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_bt_add_leaf(MtBtTree *tree, MtBtLeafFn fn, uint16_t *out_id);

/**
 * @brief Ağaca bileşik (Sequence, Selector, Inverter) düğüm ekler.
 * @param tree Etkin ağaç.
 * @param kind Bileşik düğüm türü (MT_BT_LEAF olamaz).
 * @param out_id Oluşturulan düğümün indisi.
 * @return MT_SUCCESS, geçersiz girdide MT_ERROR_INVALID_ARGUMENT veya ağaç
 * doluysa MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_bt_add_composite(MtBtTree *tree, MtBtNodeKind kind,
                             uint16_t *out_id);

/**
 * @brief Bir alt düğümü bileşik üst düğüme bağlar.
 * @param tree Etkin ağaç.
 * @param link Üst ve alt düğüm indisleri.
 * @return MT_SUCCESS, geçersiz girdide MT_ERROR_INVALID_ARGUMENT veya alt
 * düğüm kapasitesi doluysa MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_bt_attach(MtBtTree *tree, MtBtLinkSpec link);

/**
 * @brief Ağacın kök düğümünü belirler.
 * @param tree Etkin ağaç.
 * @param root_id Geçerli düğüm indisi.
 * @return MT_SUCCESS veya geçersiz girdide MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_bt_set_root(MtBtTree *tree, uint16_t root_id);

/**
 * @brief Davranış ağacını kök düğümden başlayarak bir adım yürütür.
 * @param tree Etkin ağaç.
 * @param blackboard Yaprak işlevlerine iletilen durum bağlamı (NULL olabilir).
 * @param out_status Kök düğümün dönüş durumu.
 * @return MT_SUCCESS veya geçersiz/boş ağaçta MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_bt_tick(const MtBtTree *tree, void *blackboard,
                    MtBtStatus *out_status);

#endif
