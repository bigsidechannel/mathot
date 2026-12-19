#ifndef MATHOT_MATHOT_H
#define MATHOT_MATHOT_H

#include <mathot/log.h>
#include <mathot/input.h>
#include <mathot/math2.h>

/** @file mathot.h
 * @brief mathot kütüphanesinin genel C23 arayüzü.
 */

/**
 * @brief Bağlanan kütüphanenin tam sürümünü döndürür.
 *
 * Başlatma gerektirmez ve bellek ayırmaz.
 * @return Program boyunca geçerli, salt okunur ve sıfır sonlandırmalı metin.
 * Çağıran bu metni serbest bırakmaz. İşlev hata döndürmez.
 */
const char *mt_version(void);

#endif
