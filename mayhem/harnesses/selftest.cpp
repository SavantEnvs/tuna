// Functional oracle for mayhem/test.sh: known input -> known output over the same public paths the
// harnesses fuzz (web POST song JSON, output templates, Spotify player reply, iTunes cover search).
// Prints "PASS <name>" / "FAIL <name>: ..." per check.
#include "tuna_env.hpp"
#include "../../src/query/spotify_source.hpp"
#include "../../src/query/web_source.hpp"
#include "../../src/util/web_server.hpp"
#include <QFile>
#include <cstdio>
#include <unistd.h>

static int passed = 0, failed = 0;
static void check(const char* name, const QString& got, const QString& want)
{
    if (got == want) {
        printf("PASS %s\n", name);
        passed++;
    } else {
        printf("FAIL %s: got '%s' want '%s'\n", name, qt_to_utf8(got), qt_to_utf8(want));
        failed++;
    }
}

int main()
{
    tuna_env::init();
    auto web = std::make_shared<web_source>();
    music_sources::instances.append(web);
    music_sources::select(web->id());

    // 1) web POST body -> song -> GET / JSON and templates
    auto doc = QJsonDocument::fromJson(R"J({"data":{"title":"Song.mp3","artists":["A","B"],"album":"Album",
        "status":"playing","cover_url":"n/a","release_date":{"precision":"month","month":4,"year":2001}}})J");
    web_thread::current_song.from_json(doc.object()["data"].toObject());
    tuna_env::tick(*web);
    QJsonObject o;
    web->song_info().to_json(o);
    check("post_status", o["status"].toString(), "playing");
    check("post_title_ext_removed", o["title"].toString(), "Song");
    check("post_cover_url", o["cover_url"].toString(), "http://localhost:1608/cover.png");
    check("post_release_month", QString::number(o["release_date"].toObject()["month"].toInt()), "4");
    QString q = "{title} by {artists} [{ALBUM:3}] \\{x}";
    format::execute(q);
    check("format_template", q, "Song by A, B [ALB...] {x}");

    // 2) iTunes cover search reply -> artwork download URL
    config::download_cover = true;
    config::download_missing_cover = true;
    config::cover_size = 300;
    web->reset_info();
    web_thread::current_song.from_json(QJsonDocument::fromJson(
        R"J({"title":"T","artists":["Artist"],"album":"Album","status":"playing","cover":"n/a"})J").object());
    shim::queue.clear();
    shim::urls.clear();
    shim::queue.push_back({ 200, "", R"J({"resultCount":1,"results":[{"collectionName":"Album (Deluxe)","artworkUrl60":"https://img/a/60x60bb.jpg"}]})J" });
    shim::queue.push_back({ 200, "", "COVERDATA" });
    tuna_env::tick(*web);
    check("itunes_artwork_url", shim::urls.empty() ? "" : QString::fromStdString(shim::urls.back()), "https://img/a/300x300bb.jpg");
    QFile cov(config::cover_path);
    cov.open(QIODevice::ReadOnly);
    check("itunes_cover_written", QString::fromUtf8(cov.readAll()), "COVERDATA");
    config::download_cover = false;

    // 3) Spotify player reply -> song
    CSET_BOOL(CFG_SPOTIFY_LOGGEDIN, true);
    CSET_STR(CFG_SPOTIFY_TOKEN, "token");
    CSET_INT(CFG_SPOTIFY_TOKEN_TERMINATION, 4000000000LL);
    auto sp = std::make_shared<spotify_source>();
    sp->load();
    music_sources::instances.append(sp);
    music_sources::select(sp->id());
    shim::queue.clear();
    shim::queue.push_back({ 200, "", R"J({"is_playing":true,"currently_playing_type":"track","progress_ms":5000,"device":{"is_private":false},
        "context":{"type":"playlist","uri":"spotify:playlist:x","href":"https://api/pl"},
        "item":{"name":"Track","duration_ms":200000,"artists":[{"name":"X"},{"name":"Y"}],
        "album":{"name":"Alb","release_date":"1999-12-31","images":[{"url":"https://img/c.jpg"}]}}})J" });
    shim::queue.push_back({ 200, "", R"J({"name":"My List"})J" });
    tuna_env::tick(*sp);
    auto const& s = sp->song_info();
    check("spotify_title", s.get(meta::TITLE), "Track");
    check("spotify_artists", s.get<QStringList>(meta::ARTIST).join("|"), "X|Y");
    check("spotify_album", s.get(meta::ALBUM), "Alb");
    check("spotify_playlist", s.get(meta::PLAYLIST_NAME), "My List");
    check("spotify_year", QString::number(s.get<int>(meta::RELEASE_YEAR)), "1999");
    check("spotify_status", QString::number(s.get<int>(meta::STATUS)), QString::number(state_playing));

    printf("SUMMARY passed=%d failed=%d\n", passed, failed);
    fflush(stdout);
    _exit(failed ? 1 : 0);
}
