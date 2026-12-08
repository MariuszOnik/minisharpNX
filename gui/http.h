/* HTTPS for Studio (libcurl): PC = OpenSSL with Windows certificates, Switch = the system's SSL service.
 * Blocking - call it from a worker thread. Later the same layer can become HttpClient for MiniSharp programs. */
#pragma once
#include <string>
#include <vector>

struct HttpResult {
    long status = 0;        /* HTTP status (200, 401...), 0 = no answer at all */
    std::string body;       /* the answer's text */
    std::string error;      /* curl's message when status == 0 */
};

/* body == nullptr -> GET, otherwise POST. cancel (may be NULL): set to true from another thread to abort. */
bool http_request(const std::string& url, const std::vector<std::string>& headers, const std::string* body,
                  HttpResult& out, int timeoutSec = 120, const volatile bool* cancel = nullptr);
