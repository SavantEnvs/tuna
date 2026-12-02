// The Spotify source polls the Web API (GET /v1/me/player, then the playing context's href for the
// playlist name, then the album cover) and parses the JSON in spotify_source::refresh /
// parse_track_json; a 429 reply's Retry-After header is parsed by extract_timeout. Input: the HTTP
// replies the source receives, in order — per reply: status selector byte, header block, body.
#include "tuna_env.hpp"
#include "../../src/query/spotify_source.hpp"
#include <fuzzer/FuzzedDataProvider.h>

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    tuna_env::init();
    config::download_cover = true;
    // a logged-in session whose token is still valid (no token refresh request)
    CSET_BOOL(CFG_SPOTIFY_LOGGEDIN, true);
    CSET_STR(CFG_SPOTIFY_TOKEN, "token");
    CSET_INT(CFG_SPOTIFY_TOKEN_TERMINATION, 4000000000LL);
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    static const long codes[] = { 200, 204, 429, 401, 500 };
    FuzzedDataProvider fdp(data, size);
    shim::queue.clear();
    while (fdp.remaining_bytes() > 0 && shim::queue.size() < 4) {
        long code = codes[fdp.ConsumeIntegralInRange<size_t>(0, 4)];
        std::string header = fdp.ConsumeRandomLengthString(256);
        std::string body = fdp.ConsumeRandomLengthString(1 << 16);
        shim::queue.push_back({ code, header, body });
    }
    // fresh source per input: the rate-limit back-off (m_timout_start) is per instance
    auto src = std::make_shared<spotify_source>();
    src->load();
    music_sources::instances.clear();
    music_sources::instances.append(src);
    music_sources::select(src->id());
    tuna_env::tick(*src);
    music_sources::instances.clear();
    auto* w = src->get_settings_tab();
    src.reset();
    delete w;
    return 0;
}
