// Output templates (the "format" of each output in outputs.json, edited in the GUI) are rendered by
// format::execute, a small template language: {specifier}, {specifier:N} truncation, upper-case ids,
// backslash escapes. Input: the template, rendered against a fixed song held by the selected source.
#include "tuna_env.hpp"
#include "../../src/query/web_source.hpp"
#include "../../src/util/web_server.hpp"

static std::shared_ptr<web_source> src;

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    tuna_env::init();
    src = std::make_shared<web_source>();
    music_sources::instances.append(src);
    music_sources::select(src->id());
    auto doc = QJsonDocument::fromJson(R"({"title":"Song.mp3","artists":["A","B"],"album":"Album",
        "duration":215000,"progress":1000,"status":"playing","cover_url":"n/a","label":"Label",
        "release_date":{"precision":"day","day":3,"month":4,"year":2001},"disc_number":1,"track_number":7})");
    web_thread::current_song.from_json(doc.object());
    src->refresh();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    QString q = QString::fromUtf8(reinterpret_cast<const char*>(data), int(size));
    format::execute(q);
    return 0;
}
