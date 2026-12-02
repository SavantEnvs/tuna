// When a source has no cover, music_source::download_missing_cover searches the iTunes API with the
// song's artist and album and parses the JSON reply (results[0].collectionName / artworkUrl60) before
// downloading the artwork. Reached through the public music_source::handle_cover of the query thread.
// Input: the iTunes search reply body.
#include "tuna_env.hpp"
#include "../../src/query/web_source.hpp"
#include "../../src/util/web_server.hpp"

static std::shared_ptr<web_source> src;

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    tuna_env::init();
    config::download_cover = true;
    config::download_missing_cover = true;
    src = std::make_shared<web_source>();
    music_sources::instances.append(src);
    music_sources::select(src->id());
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    src->reset_info();
    auto doc = QJsonDocument::fromJson(R"({"title":"Title","artists":["Artist"],"album":"Album",
        "status":"playing","cover":"n/a"})");
    web_thread::current_song.from_json(doc.object());
    shim::queue.clear();
    shim::queue.push_back({ 200, "", std::string(reinterpret_cast<const char*>(data), size) });
    tuna_env::tick(*src);
    return 0;
}
