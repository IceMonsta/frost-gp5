/* The real settings-save path with simulated flash. */
#include "slot_editor_host.c"
API void hs_home(unsigned home){globals.home=home;settings_dirty=1;settings_leave();host_write_now();}
