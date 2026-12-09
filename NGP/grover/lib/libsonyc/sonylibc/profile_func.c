/*
 * The hooks gcc's -finstrument-functions calls on a function's entry and exit: nothing
 * is done with them. Weak: a program may have its own.
 */

void __cyg_profile_func_enter(void *, void *) __attribute__((__weak__));
void __cyg_profile_func_exit(void *, void *) __attribute__((__weak__));

void
__cyg_profile_func_enter(void *this_fn, void *call_site)
{
}

void
__cyg_profile_func_exit(void *this_fn, void *call_site)
{
}
