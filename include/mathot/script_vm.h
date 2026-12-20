#ifndef MATHOT_SCRIPT_VM_H
#define MATHOT_SCRIPT_VM_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file script_vm.h
 * @brief Güvenli C23 baytkod sanal makinesi ve içerik tabanlı canlı yenileme.
 */

/** @brief VM yığın ve yazmaç kapasiteleri. */
enum { MT_VM_STACK_MAX = 64, MT_VM_VARS_MAX = 32 };

/** @brief Desteklenen baytkod komutları. */
typedef enum {
  MT_VM_HALT = 0,  /**< Programı sonlandır. */
  MT_VM_PUSH = 1,  /**< Sabit tam sayıyı yığına it. */
  MT_VM_ADD = 2,   /**< Üst iki değeri topla. */
  MT_VM_SUB = 3,   /**< Üst iki değerin farkını al. */
  MT_VM_MUL = 4,   /**< Üst iki değeri çarp. */
  MT_VM_LOAD = 5,  /**< Değişkeni yığına yükle. */
  MT_VM_STORE = 6, /**< Yığından değişkene yaz. */
  MT_VM_LT = 7,    /**< Küçüktür karşılaştırması (0/1). */
  MT_VM_JMP = 8,   /**< Koşulsuz atlama. */
  MT_VM_JZ = 9,    /**< Yığın tepesi sıfırsa atla. */
} MtVmOp;

/** @brief Tek bir baytkod komutu. */
typedef struct {
  MtVmOp op;       /**< İşlem kodu. */
  int64_t operand; /**< Sabit, değişken veya hedef dizin. */
} MtVmInstr;

/** @brief Yürütme sonunda okunabilen VM durumu. */
typedef struct {
  int64_t vars[MT_VM_VARS_MAX]; /**< Yazmaç değişkenleri. */
  int64_t top;                  /**< Yığın tepesi (boşta 0). */
  size_t steps_executed;        /**< Yürütülen komut sayısı. */
} MtVmResult;

/** @brief Dosya içerik özetiyle canlı yenileme damgası. */
typedef struct {
  uint64_t hash; /**< 64 bit FNV-1a içerik özeti. */
  size_t size;   /**< Dosya boyutu (bayt). */
  bool valid;    /**< İlk okuma yapıldı mı? */
} MtFileStamp;

/** @brief Yürütülecek baytkod programı ve adım sınırı. */
typedef struct {
  const MtVmInstr *code; /**< Komut dizisi. */
  size_t length;         /**< Komut sayısı. */
  size_t max_steps;      /**< Pozitif azami yürütme adımı. */
} MtVmProgram;

/** @brief Baytkod programını adım sınırıyla güvenli biçimde yürütür. */
MtResult mt_vm_run(MtVmProgram program, MtVmResult *out);

/** @brief Dosya içeriğinin önceki damgadan farklı olup olmadığını denetler. */
MtResult mt_hotreload_check(const char *path, MtFileStamp *stamp,
                            bool *out_changed);

#endif
