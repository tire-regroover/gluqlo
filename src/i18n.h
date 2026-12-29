#ifndef I18N_H
#define I18N_H

#include <stddef.h>

/* Initialize i18n system: load translations for the current locale.
   Call once at startup before any UI rendering. */
void i18n_init(void);

/* Clean up: free translation memory. Call on shutdown. */
void i18n_cleanup(void);

/* Look up a translated string by its English key.
   Returns the translated string if found, or the key itself as fallback. */
const char *i18n(const char *key);

/* Force a specific locale (e.g., "fr_FR.UTF-8", "en_US.UTF-8").
   Useful for testing. If NULL, uses LC_MESSAGES environment variable. */
void i18n_set_locale(const char *locale);

#endif
