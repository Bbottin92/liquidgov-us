// http_headers.cpp: reading cookies, theme, device and other values out of request headers
#include "site/core/http.hpp"
#include "site/core/adapters_store.hpp"
#include "site/ui/favicon_cookies.hpp"

namespace liquidgov::site {

std::string cookie_of(const std::string& headers) {
    auto pos=headers.find("Cookie:"); if(pos==std::string::npos) pos=headers.find("cookie:");
    if(pos==std::string::npos) return {};
    auto end=headers.find("\r\n",pos); std::string line=headers.substr(pos,end-pos);
    auto k=line.find("lg_session="); if(k==std::string::npos) return {};
    k+=11; auto sc=line.find(';',k); return line.substr(k, sc==std::string::npos?std::string::npos:sc-k);
}
// "dark", "light", or "" -- "" means no explicit choice was ever saved, so
// the page stamps no data-theme attribute at all and prefers-color-scheme
// alone decides (see assets/site.css's dark block). Set once per request (handle()
// is the whole site's single-threaded synchronous entry point, so a
// thread_local read at render time is exactly one request's worth of
// state, never shared or stale across requests).
std::string theme_of(const std::string& headers) {
    auto pos=headers.find("Cookie:"); if(pos==std::string::npos) pos=headers.find("cookie:");
    if(pos==std::string::npos) return {};
    auto end=headers.find("\r\n",pos); std::string line=headers.substr(pos,end-pos);
    auto k=line.find("lg_theme="); if(k==std::string::npos) return {};
    k+=9; auto sc=line.find(';',k);
    std::string v = line.substr(k, sc==std::string::npos?std::string::npos:sc-k);
    return (v=="dark"||v=="light") ? v : std::string{};
}

bool drop_off_of(const std::string& headers) {
    auto pos=headers.find("Cookie:"); if(pos==std::string::npos) pos=headers.find("cookie:");
    if(pos==std::string::npos) return false;
    auto end=headers.find("\r\n",pos); std::string line=headers.substr(pos,end-pos);
    auto k=line.find("lg_drop="); if(k==std::string::npos) return false;
    k+=8; auto sc=line.find(';',k);
    return line.substr(k, sc==std::string::npos?std::string::npos:sc-k)=="off";
}

bool nsfw_on_of(const std::string& headers) {
    auto pos=headers.find("Cookie:"); if(pos==std::string::npos) pos=headers.find("cookie:");
    if(pos==std::string::npos) return false;
    auto end=headers.find("\r\n",pos); std::string line=headers.substr(pos,end-pos);
    auto k=line.find("lg_nsfw="); if(k==std::string::npos) return false;
    k+=8; auto sc=line.find(';',k);
    return line.substr(k, sc==std::string::npos?std::string::npos:sc-k)=="on";
}
std::string header_value(const std::string& headers, const std::string& name) {
    std::string key = name + ":";
    auto pos = headers.find(key);
    if (pos == std::string::npos) {
        key = name;
        for (char& c : key) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        pos = headers.find(key + ":");
        if (pos == std::string::npos) return {};
        key += ":";
    }
    pos += key.size();
    while (pos < headers.size() && headers[pos]==' ') ++pos;
    auto end = headers.find("\r\n", pos);
    if (end == std::string::npos) return headers.substr(pos);
    return headers.substr(pos, end-pos);
}
// The client's address. nginx (on this machine) appends the address it saw to X-Forwarded-For
// ($proxy_add_x_forwarded_for), so only the LAST entry is trustworthy; anything before it was sent by the client and
// can be made up (until 2026-11-13 this took the first entry, so login throttling could be dodged with a fake header).
// The header is believed only from a loopback peer (nginx); a direct connection is judged by its own address.
std::string forwarded_ip(const std::string& req, const std::string& peer) {
    const bool via_proxy = peer.rfind("127.", 0) == 0;
    auto xff = via_proxy ? header_value(req, "X-Forwarded-For") : std::string();
    if (xff.empty()) return peer;
    auto comma = xff.rfind(',');
    std::string last = comma == std::string::npos ? xff : xff.substr(comma + 1);
    while (!last.empty() && (last.front()==' '||last.front()=='\t')) last.erase(last.begin());
    while (!last.empty() && (last.back()==' '||last.back()=='\t')) last.pop_back();
    return last.empty() ? peer : last;
}
std::string device_label_from(const std::string& headers, const std::string& ip) {
    auto ua = header_value(headers, "User-Agent");
    std::string label;
    if (ua.find("Firefox") != std::string::npos) label = "Firefox";
    else if (ua.find("Edg/") != std::string::npos) label = "Edge";
    else if (ua.find("Chrome") != std::string::npos) label = "Chrome";
    else if (ua.find("Safari") != std::string::npos) label = "Safari";
    else if (ua.find("curl") != std::string::npos) label = "curl";
    else if (!ua.empty()) label = "web";
    else label = "web";
    if (!ip.empty()) label += " · " + ip;
    if (label.size() > 80) label.resize(80);
    return label;
}

}  // namespace liquidgov::site
