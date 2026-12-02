// Shared setup for the tuna harnesses: what OBS would provide the plugin at load time.
#pragma once
#include "../../src/query/music_source.hpp"
#include "../../src/query/song.hpp"
#include "../../src/util/config.hpp"
#include "../../src/util/format.hpp"
#include "../../src/util/tuna_thread.hpp"
#include "../../src/util/utility.hpp"
#include "curl_shim.hpp"
#include <QApplication>
#include <QJsonDocument>
#include <cstdlib>
#include <string>
#include <util/config-file.h>

namespace tuna_env {
inline QString dir;

// Every format specifier, as a user would put them into an output template.
inline QString all_specifiers_template()
{
    QString t;
    for (auto const& s : format::get_specifiers())
        t += "{" + s->get_id() + "} {" + s->get_id().toUpper() + ":5} ";
    return t;
}

// One QApplication (offscreen: source ctors create their Qt settings widgets), a scratch dir under
// $TMPDIR for the cover/lyrics/output files, an OBS config_t for the CGET_ and CSET_ macros, and the
// format specifiers.
inline void init()
{
    setenv("QT_QPA_PLATFORM", "offscreen", 0);
    static int argc = 1;
    static char arg0[] = "tuna_fuzz";
    static char* argv[] = { arg0, nullptr };
    new QApplication(argc, argv);
    const char* t = getenv("TMPDIR");
    std::string tmpl = std::string(t && *t ? t : "/tmp") + "/tuna-XXXXXX";
    if (!mkdtemp(&tmpl[0]))
        abort();
    dir = QString::fromStdString(tmpl);
    config::instance = config_create(qt_to_utf8((dir + "/tuna.ini")));
    CSET_BOOL(CFG_REMOVE_EXTENSIONS, true); // upstream default (config::init)
    config::cover_path = dir + "/cover.png";
    config::lyrics_path = dir + "/lyrics.txt";
    config::cover_placeholder = dir + "/placeholder.png";
    config::webserver_port = 1608;
    config::download_cover = false;
    config::download_lyrics = false;
    format::init();
    config::outputs.clear();
    config::outputs.push_back({ all_specifiers_template(), dir + "/output.txt", "", false });
}

// One tick of tuna's query thread (tuna_thread::thread_method): refresh the selected source, publish
// the copy the web server serves, write the outputs, then cover handling.
inline void tick(music_source& src)
{
    src.refresh();
    src.post_refresh();
    song s = src.song_info();
    tuna_thread::copy = s;
    util::handle_outputs(s);
    if (config::download_cover)
        src.handle_cover();
    // what GET / serves (web_server.cpp handle_info_get)
    QJsonObject obj;
    tuna_thread::copy.to_json(obj);
    QJsonDocument doc(obj);
    (void)doc.toJson(QJsonDocument::Indented);
}
}
