// The last.fm source (user.getrecenttracks JSON -> lastfm_source::refresh / parse_song, then the cover
// download) and the Icecast source (status-json.xsl -> icecast_source::refresh) parse JSON from a
// remote server through libcurl. Input: byte 0 picks the source (even: last.fm, odd: Icecast), the
// rest is the HTTP 200 reply body.
#include "tuna_env.hpp"
#include "../../src/query/icecast_source.hpp"
#include "../../src/query/lastfm_source.hpp"

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    tuna_env::init();
    config::download_cover = true;
    CSET_STR(CFG_LASTFM_USERNAME, "user");
    CSET_STR(CFG_LASTFM_API_KEY, "key"); // a custom key: no client-side rate limit between inputs
    CSET_STR(CFG_ICECAST_URL, "http://radio.invalid:8000");
    return 0;
}

template<class T>
static void run(std::string body)
{
    // fresh source per input: each keeps per-instance poll state (next refresh, "response too big")
    auto src = std::make_shared<T>();
    src->load();
    music_sources::instances.clear();
    music_sources::instances.append(src);
    music_sources::select(src->id());
    shim::queue.clear();
    shim::queue.push_back({ 200, "", std::move(body) });
    tuna_env::tick(*src);
    music_sources::instances.clear();
    auto* w = src->get_settings_tab();
    src.reset();
    delete w;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size < 1)
        return -1;
    std::string body(reinterpret_cast<const char*>(data) + 1, size - 1);
    if (data[0] % 2 == 0)
        run<lastfm_source>(std::move(body));
    else
        run<icecast_source>(std::move(body));
    return 0;
}
