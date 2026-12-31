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
   Controls the WHOLE locale: UI catalogue plus LC_TIME/LC_CTYPE, so date
   lines switch language too. If NULL, uses the environment. */
void i18n_set_locale(const char *locale);

/* Changes every time i18n_set_locale() runs. Date caches compare against it
   so a language switch rebuilds them even mid-day. */
unsigned i18n_locale_epoch(void);

#endif
