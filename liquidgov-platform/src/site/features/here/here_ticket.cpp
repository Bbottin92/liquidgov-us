// here_ticket.cpp: one-use tickets that let a browser open a room connection
#include "site/features/here/here.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/core/state.hpp"
#include "site/core/text.hpp"
#include "site/core/ws_limits.hpp"
#include "site/ui/assets.hpp"
#include "site/ui/favicon_cookies.hpp"
#include "liquidgov/platform/session.hpp"

namespace liquidgov::site {

namespace {
struct HereTicket { std::string user; std::chrono::steady_clock::time_point until; };
std::mutex& ticket_mu() { static std::mutex m; return m; }
std::map<std::string, HereTicket>& tickets() { static std::map<std::string, HereTicket> t; return t; }
// the ticket's user, or "" (unknown, used, or expired); a ticket works once
std::string take_ticket(const std::string& t) {
    if (t.size() < 32 || t.size() > 128) return "";
    std::lock_guard<std::mutex> lock(ticket_mu());
    auto it = tickets().find(t);
    if (it == tickets().end()) return "";
    const HereTicket k = it->second;
    tickets().erase(it);
    return k.until > std::chrono::steady_clock::now() ? k.user : "";
}
}  // namespace

std::string here_ticket_for(const std::string& user) {
    const auto now = std::chrono::steady_clock::now();
    const std::string t = liquidgov::platform::generate_session_id();
    std::lock_guard<std::mutex> lock(ticket_mu());
    auto& all = tickets();
    if (all.size() > 5000)
        for (auto it = all.begin(); it != all.end();) it = it->second.until <= now ? all.erase(it) : std::next(it);
    if (all.size() > 20000) return "";   // never grows without bound
    all[t] = HereTicket{user, now + std::chrono::seconds(30)};
    return t;
}

// The wire code (here.cpp) takes a ticket through this; the store itself stays private to this file.
std::string here_take_ticket(const std::string& t) { return take_ticket(t); }

}  // namespace liquidgov::site
