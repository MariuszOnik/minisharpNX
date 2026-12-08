/* HTTPS for Studio - see http.h */
#include "http.h"
#include <curl/curl.h>
#ifdef __SWITCH__
#include <switch.h>
#endif

namespace {

size_t on_data(char* p, size_t sz, size_t n, void* ud) {
    static_cast<std::string*>(ud)->append(p, sz * n);
    return sz * n;
}

int on_progress(void* ud, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    const volatile bool* cancel = static_cast<const volatile bool*>(ud);
    return cancel && *cancel ? 1 : 0;   /* non-zero = abort */
}

bool g_init;

} // namespace

bool http_request(const std::string& url, const std::vector<std::string>& headers, const std::string* body,
                  HttpResult& out, int timeoutSec, const volatile bool* cancel) {
    out = HttpResult();
#ifdef __SWITCH__
    /* sockets only for the request: left open at exit they crash the system's bsdsocket module (see main_switch.c).
       If nxlink already opened them, the call fails and we use the open ones without closing them. */
    bool ownSockets = R_SUCCEEDED(socketInitializeDefault());
#endif
    if (!g_init) { curl_global_init(CURL_GLOBAL_DEFAULT); g_init = true; }
    CURL* c = curl_easy_init();
    if (!c) { out.error = "curl_easy_init"; return false; }
    struct curl_slist* hl = nullptr;
    for (const std::string& h : headers) hl = curl_slist_append(hl, h.c_str());
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, hl);
    if (body) {
        curl_easy_setopt(c, CURLOPT_POSTFIELDS, body->c_str());
        curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)body->size());
    }
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, on_data);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &out.body);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, on_progress);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, (void*)cancel);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 20L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, (long)timeoutSec);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "MiniSharpNX-Studio");
#ifndef __SWITCH__
    curl_easy_setopt(c, CURLOPT_SSL_OPTIONS, (long)CURLSSLOPT_NATIVE_CA);   /* Windows' certificate store */
#endif
    CURLcode rc = curl_easy_perform(c);
    if (rc == CURLE_OK) curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &out.status);
    else out.error = rc == CURLE_ABORTED_BY_CALLBACK ? "przerwano" : curl_easy_strerror(rc);
    curl_slist_free_all(hl);
    curl_easy_cleanup(c);
#ifdef __SWITCH__
    if (ownSockets) socketExit();
#endif
    return rc == CURLE_OK;
}
