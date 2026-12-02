// Host side of the OBS 31 frontend API the plugin calls (see mayhem/compat/obs31_frontend.h): the
// user config is the scratch config_t the harness created (config::instance).
#include "../compat/obs31_frontend.h"
#include "../../src/util/config.hpp"
extern "C" config_t* obs_frontend_get_user_config(void) { return config::instance; }
