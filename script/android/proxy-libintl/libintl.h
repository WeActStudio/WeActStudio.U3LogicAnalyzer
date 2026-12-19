/*
 * Minimal stand-in for GNU libintl, for targets whose C library carries no
 * gettext at all. Android's bionic is one: without this, glib refuses to
 * configure, because it needs the calls to exist even when no translation
 * is ever loaded.
 *
 * Every message comes back unchanged. That is what the real libintl does
 * when no catalogue matches, so a build against this behaves like a build
 * against gettext with the catalogues missing.
 */
#ifndef PROXY_LIBINTL_H
#define PROXY_LIBINTL_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef LIBINTL_DEPRECATED
#define LIBINTL_DEPRECATED
#endif

char *gettext(const char *msgid);
char *dgettext(const char *domainname, const char *msgid);
char *dcgettext(const char *domainname, const char *msgid, int category);
char *ngettext(const char *msgid1, const char *msgid2, unsigned long int n);
char *dngettext(const char *domainname, const char *msgid1,
                const char *msgid2, unsigned long int n);
char *dcngettext(const char *domainname, const char *msgid1,
                 const char *msgid2, unsigned long int n, int category);
char *textdomain(const char *domainname);
char *bindtextdomain(const char *domainname, const char *dirname);
char *bind_textdomain_codeset(const char *domainname, const char *codeset);

#ifdef __cplusplus
}
#endif

#endif /* PROXY_LIBINTL_H */
