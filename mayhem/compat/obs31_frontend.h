// Debian's libobs-frontend-api is OBS 30.2; upstream targets OBS 31 (buildspec.json), which added
// obs_frontend_get_user_config(). The harnesses play the OBS frontend (host) and define it in
// mayhem/harnesses/obs_host.cpp, returning the plugin's config.
#pragma once
#include <util/config-file.h>
#ifdef __cplusplus
extern "C" {
#endif
config_t* obs_frontend_get_user_config(void);
#ifdef __cplusplus
}
#endif
