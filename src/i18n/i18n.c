#include <mathot/i18n.h>
#include <stdbool.h>
#include <string.h>

static void copy_cstr(char *dst, size_t cap, const char *src) {
  size_t i = 0;
  while (i + 1U < cap && src[i] != '\0') {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = '\0';
}

MtResult mt_i18n_init(MtI18n *table, const char *default_locale) {
  if (!table || !default_locale || default_locale[0] == '\0') {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *table = (MtI18n){0};
  copy_cstr(table->active_locale, MT_I18N_LOCALE_MAX, default_locale);
  return MT_SUCCESS;
}

MtResult mt_i18n_set_locale(MtI18n *table, const char *locale) {
  if (!table || !locale || locale[0] == '\0') {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  copy_cstr(table->active_locale, MT_I18N_LOCALE_MAX, locale);
  return MT_SUCCESS;
}

MtResult mt_i18n_add(MtI18n *table, MtI18nBinding binding) {
  if (!table || !binding.locale || binding.locale[0] == '\0' || !binding.key ||
      binding.key[0] == '\0' || !binding.value) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0; i < table->count; ++i) {
    if (strcmp(table->entries[i].locale, binding.locale) == 0 &&
        strcmp(table->entries[i].key, binding.key) == 0) {
      copy_cstr(table->entries[i].value, MT_I18N_VALUE_MAX, binding.value);
      return MT_SUCCESS;
    }
  }
  if (table->count >= MT_I18N_MAX_ENTRIES) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtI18nEntry *e = &table->entries[table->count++];
  copy_cstr(e->locale, MT_I18N_LOCALE_MAX, binding.locale);
  copy_cstr(e->key, MT_I18N_KEY_MAX, binding.key);
  copy_cstr(e->value, MT_I18N_VALUE_MAX, binding.value);
  return MT_SUCCESS;
}

const char *mt_i18n_get(const MtI18n *table, const char *key) {
  if (!table || !key) {
    return "";
  }
  for (size_t i = 0; i < table->count; ++i) {
    if (strcmp(table->entries[i].locale, table->active_locale) == 0 &&
        strcmp(table->entries[i].key, key) == 0) {
      return table->entries[i].value;
    }
  }
  return key;
}

const char *mt_i18n_plural(const MtI18n *table, MtI18nPluralQuery query) {
  const char *chosen =
      (query.count == 1U) ? query.singular_key : query.plural_key;
  return mt_i18n_get(table, chosen);
}
