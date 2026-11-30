/*
 * The hooks gcc's -finstrument-functions calls on a function's entry and exit: nothing
 * is done with them.
 */

void __cyg_profile_func_enter(void *, void *);
void __cyg_profile_func_exit(void *, void *);

void
__cyg_profile_func_enter(void *this_fn, void *call_site)
{
}

void
__cyg_profile_func_exit(void *this_fn, void *call_site)
{
}
