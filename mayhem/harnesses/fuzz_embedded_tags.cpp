// For local files (MPD source) tuna extracts the embedded cover (cover::find_embedded_cover: ID3v2 APIC,
// APE, FLAC, MP4, ASF, Opus pictures) and lyrics (lyrics::find_embedded_lyrics) with TagLib, writing them
// to the cover/lyrics output paths. Input: byte 0 picks the file extension TagLib dispatches on, the rest
// is the audio file.
#include "tuna_env.hpp"
#include "../../src/util/cover_tag_handler.hpp"
#include "../../src/util/lyrics_handler.hpp"
#include <QFile>

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    tuna_env::init();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    static const char* exts[] = { "mp3", "flac", "m4a", "wma", "ape", "mpc", "opus", "ogg" };
    if (size < 1)
        return -1;
    QString path = tuna_env::dir + "/track." + exts[data[0] % 8];
    {
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            abort();
        f.write(reinterpret_cast<const char*>(data) + 1, qint64(size - 1));
    }
    cover::find_embedded_cover(path);
    lyrics::find_embedded_lyrics(path);
    QFile::remove(path);
    return 0;
}
