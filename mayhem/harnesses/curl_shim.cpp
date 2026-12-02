// Network mock for the fuzz harnesses: a link-time stand-in for the libcurl easy API (libcurl is not
// linked). tuna fetches every remote API response (Spotify, iTunes, last.fm, Icecast) with libcurl; this
// shim replays the responses the harness queued (body -> WRITEFUNCTION, headers -> HEADERFUNCTION,
// status -> CURLINFO_RESPONSE_CODE) instead of touching the network. Only libcurl is replaced; all tuna
// code runs unmodified.
#define CURL_DISABLE_TYPECHECK 1
#include "curl_shim.hpp"
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <curl/curl.h>

namespace shim {
std::deque<response> queue;
std::vector<std::string> urls;
}

struct shim_handle {
    curl_write_callback write_cb = nullptr;
    void* write_data = nullptr;
    curl_write_callback header_cb = nullptr;
    void* header_data = nullptr;
    long code = 0;
};

extern "C" {
CURL* curl_easy_init(void) { return reinterpret_cast<CURL*>(new shim_handle); }

CURLcode curl_easy_setopt(CURL* c, CURLoption opt, ...)
{
    auto* h = reinterpret_cast<shim_handle*>(c);
    va_list ap;
    va_start(ap, opt);
    switch (opt) {
    case CURLOPT_WRITEFUNCTION: h->write_cb = va_arg(ap, curl_write_callback); break;
    case CURLOPT_WRITEDATA: h->write_data = va_arg(ap, void*); break;
    case CURLOPT_HEADERFUNCTION: h->header_cb = va_arg(ap, curl_write_callback); break;
    case CURLOPT_HEADERDATA: h->header_data = va_arg(ap, void*); break;
    case CURLOPT_URL: {
        const char* u = va_arg(ap, const char*);
        shim::urls.emplace_back(u ? u : "");
        break;
    }
    default: break;
    }
    va_end(ap);
    return CURLE_OK;
}

CURLcode curl_easy_perform(CURL* c)
{
    auto* h = reinterpret_cast<shim_handle*>(c);
    // An unqueued request is answered 404 with no body (never a transport error: spotify_source's
    // execute_command keeps a process-wide back-off after one, which would leak into later inputs).
    if (shim::queue.empty()) {
        h->code = 404;
        return CURLE_OK;
    }
    shim::response r = std::move(shim::queue.front());
    shim::queue.pop_front();
    h->code = r.code;
    // like libcurl: HEADERFUNCTION is called once per complete header line (each ending in '\n')
    if (h->header_cb && !r.header.empty()) {
        size_t pos = 0;
        while (pos < r.header.size()) {
            size_t nl = r.header.find('\n', pos);
            std::string line = r.header.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
            pos = nl == std::string::npos ? r.header.size() : nl + 1;
            if (line.empty() || line.back() != '\r')
                line += '\r';
            line += '\n';
            h->header_cb(&line[0], 1, line.size(), h->header_data);
        }
    }
    if (h->write_cb && !r.body.empty()) {
        std::string b = r.body;
        h->write_cb(&b[0], 1, b.size(), h->write_data);
    }
    return CURLE_OK;
}

CURLcode curl_easy_getinfo(CURL* c, CURLINFO info, ...)
{
    auto* h = reinterpret_cast<shim_handle*>(c);
    va_list ap;
    va_start(ap, info);
    if (info == CURLINFO_RESPONSE_CODE)
        *va_arg(ap, long*) = h->code;
    va_end(ap);
    return CURLE_OK;
}

void curl_easy_cleanup(CURL* c) { delete reinterpret_cast<shim_handle*>(c); }
const char* curl_easy_strerror(CURLcode) { return "shim"; }

struct curl_slist* curl_slist_append(struct curl_slist* l, const char* s)
{
    auto* n = static_cast<curl_slist*>(calloc(1, sizeof(curl_slist)));
    n->data = strdup(s ? s : "");
    if (!l)
        return n;
    auto* t = l;
    while (t->next)
        t = t->next;
    t->next = n;
    return l;
}

void curl_slist_free_all(struct curl_slist* l)
{
    while (l) {
        auto* n = l->next;
        free(l->data);
        free(l);
        l = n;
    }
}

curl_version_info_data* curl_version_info(CURLversion)
{
    static curl_version_info_data d {};
    d.version = "shim";
    return &d;
}
}
