/*
 * Static locale mbstate_t guard initializer TU.
 */

#include <cwchar>

void gk_init_locale_mbstate()
{
	static std::mbstate_t s_mbstate = std::mbstate_t();
	(void)s_mbstate;
}
