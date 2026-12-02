// tuna's web server (util/web_server.cpp, listens on 0.0.0.0:1608) takes the now-playing song as JSON in
// a POST body: handle_post parses it with QJsonDocument::fromJson, takes the "data" object and hands it to
// song::from_json. The web source then serves it to the query thread, which renders the output
// templates (format::execute over every specifier), writes the outputs and serves it back on GET / via
// song::to_json. Input: the raw POST body.
#include "tuna_env.hpp"
#include "../../src/query/web_source.hpp"
#include "../../src/util/web_server.hpp"
#include <QJsonParseError>

static std::shared_ptr<web_source> src;

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    tuna_env::init();
    src = std::make_shared<web_source>();
    music_sources::instances.append(src);
    music_sources::select(src->id());
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    src->reset_info();
    web_thread::current_song.clear();
    // handle_post: utf8_to_qt(req.body.c_str()) -> toUtf8 -> fromJson
    std::string body(reinterpret_cast<const char*>(data), size);
    auto str = utf8_to_qt(body.c_str());
    QJsonParseError err {};
    QJsonDocument doc = QJsonDocument::fromJson(str.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return 0;
    auto const d = doc.object()["data"];
    if (!d.isObject())
        return 0;
    web_thread::current_song.from_json(d.toObject());
    tuna_env::tick(*src);
    return 0;
}
