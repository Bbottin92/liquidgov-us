// http_wire.cpp: raw header lines and chunked request bodies
#include "site/core/http.hpp"
#include "site/core/adapters_store.hpp"
#include "site/ui/favicon_cookies.hpp"

namespace liquidgov::site {

std::string header_line_value(const std::string& headers, const char* name) {
    const std::size_t nlen = std::strlen(name);
    std::size_t i = 0;
    while (i < headers.size()) {
        std::size_t e = headers.find('\n', i);
        if (e == std::string::npos) e = headers.size();
        if (e - i >= nlen) {
            bool match = true;
            for (std::size_t k = 0; k < nlen; ++k) {
                char a = headers[i+k], b = name[k];
                if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
                if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
                if (a != b) { match = false; break; }
            }
            if (match && i + nlen < headers.size() && headers[i+nlen] == ':') {
                std::size_t v = i + nlen + 1;
                while (v < e && (headers[v]==' '||headers[v]=='\t')) ++v;
                std::size_t end = e;
                if (end > v && headers[end-1]=='\r') --end;
                return headers.substr(v, end-v);
            }
        }
        i = e + 1;
    }
    return {};
}

bool chunked_complete(const std::string& body) {
    std::size_t i = 0;
    while (i < body.size()) {
        auto nl = body.find("\r\n", i);
        if (nl == std::string::npos) return false;
        std::string sz = body.substr(i, nl-i);
        auto semi = sz.find(';');
        if (semi != std::string::npos) sz = sz.substr(0, semi);
        std::size_t n = 0;
        try { n = std::stoul(sz, nullptr, 16); } catch (...) { return false; }
        i = nl + 2;
        if (n == 0) return true;
        if (i + n + 2 > body.size()) return false;
        i += n + 2;
    }
    return false;
}

std::string decode_chunked(const std::string& body) {
    std::string out;
    std::size_t i = 0;
    while (i < body.size()) {
        auto nl = body.find("\r\n", i);
        if (nl == std::string::npos) break;
        std::string sz = body.substr(i, nl-i);
        auto semi = sz.find(';');
        if (semi != std::string::npos) sz = sz.substr(0, semi);
        std::size_t n = 0;
        try { n = std::stoul(sz, nullptr, 16); } catch (...) { break; }
        i = nl + 2;
        if (n == 0) break;
        if (i + n > body.size()) break;
        out.append(body, i, n);
        i += n;
        if (i + 2 <= body.size()) i += 2;
    }
    return out;
}

// Reads one request: `req` gets the request line and headers (ending in
// "\r\n\r\n"), `body` the body, kept apart so a 100 MB upload is held
// once, not copied into a header+body string and again for handle() (a
// 0.5 GB server, review 2026-10-27). max_body_for(headers) is this
// request's body limit (kMaxBody, or a program sender's /mail/big limit,
// see request_body_limit). Over it, *too_large is set and *declared gets
// the Content-Length (0 if unknown) so the caller can answer 413 and drain
// what the client still sends instead of handling a cut-off upload.
bool read_http_request(int fd, std::string& req, std::string& body,
                       const std::function<std::size_t(const std::string&)>& max_body_for,
                       bool* too_large, std::size_t* declared) {
    req.clear();
    body.clear();
    *too_large = false;
    *declared = 0;
    char buf[8192];
    auto more = [&]() -> ssize_t {
        ssize_t n = recv(fd, buf, sizeof(buf), 0);
        if (n > 0) req.append(buf, static_cast<std::size_t>(n));
        return n;
    };
    while (req.find("\r\n\r\n") == std::string::npos && req.find("\n\n") == std::string::npos) {
        if (more() <= 0) return !req.empty();
        if (req.size() > 1024 * 1024) return false;
    }
    if (req.find("\r\n\r\n") == std::string::npos) {
        std::string n;
        n.reserve(req.size() + 16);
        for (std::size_t i = 0; i < req.size(); ++i) {
            if (req[i] == '\n' && (i == 0 || req[i-1] != '\r')) n += "\r\n";
            else n += req[i];
        }
        req.swap(n);
    }
    auto sep = req.find("\r\n\r\n");
    if (sep == std::string::npos) return false;
    const std::size_t body_start = sep + 4;
    std::string headers = req.substr(0, sep);
    const std::size_t max_body = max_body_for(headers);

    std::string expect = header_line_value(headers, "Expect");
    std::string te = header_line_value(headers, "Transfer-Encoding");
    std::string cl = header_line_value(headers, "Content-Length");
    for (char& c : te) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    bool chunked = te.find("chunked") != std::string::npos;

    body.assign(req, body_start, std::string::npos); // what arrived with the headers (a few KB at most)
    req.resize(body_start);

    if (!chunked && !cl.empty()) {
        std::size_t need = 0;
        try { need = static_cast<std::size_t>(std::stoull(cl)); } catch (...) { need = 0; }
        if (need > max_body) { *too_large = true; *declared = need; return false; }
        if (!expect.empty() && body.empty()) {
            std::string low = expect;
            for (char& c : low) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            if (low.find("100-continue") != std::string::npos) {
                const char msg[] = "HTTP/1.1 100 Continue\r\n\r\n";
                send(fd, msg, sizeof(msg) - 1, 0);
            }
        }
        body.reserve(need);
        while (body.size() < need) {
            ssize_t n = recv(fd, buf, sizeof(buf), 0);
            if (n <= 0) break;
            body.append(buf, static_cast<std::size_t>(n));
        }
        if (body.size() > need) body.resize(need);
        return true;
    }

    if (!expect.empty() && body.empty()) {
        std::string low = expect;
        for (char& c : low) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        if (low.find("100-continue") != std::string::npos) {
            const char msg[] = "HTTP/1.1 100 Continue\r\n\r\n";
            send(fd, msg, sizeof(msg) - 1, 0);
        }
    }

    if (chunked) {
        while (!chunked_complete(body)) {
            ssize_t n = recv(fd, buf, sizeof(buf), 0);
            if (n <= 0) break;
            body.append(buf, static_cast<std::size_t>(n));
            if (body.size() > max_body) { *too_large = true; return false; } // chunked: no length to drain to
        }
        body = decode_chunked(body);
        if (body.size() > max_body) { *too_large = true; return false; }
    }
    return true;
}

}  // namespace liquidgov::site
