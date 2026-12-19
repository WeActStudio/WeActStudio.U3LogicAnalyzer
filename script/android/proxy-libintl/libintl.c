#include "libintl.h"

#include <stddef.h>

char *gettext(const char *msgid)
{
	return (char *)msgid;
}

char *dgettext(const char *domainname, const char *msgid)
{
	(void)domainname;
	return (char *)msgid;
}

char *dcgettext(const char *domainname, const char *msgid, int category)
{
	(void)domainname;
	(void)category;
	return (char *)msgid;
}

char *ngettext(const char *msgid1, const char *msgid2, unsigned long int n)
{
	return (char *)(n == 1 ? msgid1 : msgid2);
}

char *dngettext(const char *domainname, const char *msgid1,
		const char *msgid2, unsigned long int n)
{
	(void)domainname;
	return (char *)(n == 1 ? msgid1 : msgid2);
}

char *dcngettext(const char *domainname, const char *msgid1,
		 const char *msgid2, unsigned long int n, int category)
{
	(void)domainname;
	(void)category;
	return (char *)(n == 1 ? msgid1 : msgid2);
}

char *textdomain(const char *domainname)
{
	(void)domainname;
	return NULL;
}

char *bindtextdomain(const char *domainname, const char *dirname)
{
	(void)domainname;
	(void)dirname;
	return NULL;
}

char *bind_textdomain_codeset(const char *domainname, const char *codeset)
{
	(void)domainname;
	(void)codeset;
	return NULL;
}
