#include "site/features/mail/mail_routes.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/core/multipart.hpp"
#include "site/core/names_categories.hpp"
#include "site/features/mail/mail_attachments.hpp"
#include "site/features/mail/mail_pages.hpp"
#include "site/features/pains/pains.hpp"
#include "site/ui/wrap.hpp"

namespace liquidgov::site {

std::optional<std::string> mail_routes_read(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="GET"&&path=="/mail/group/new") {
        if(!acc) return need_login();
        return http_redir("/mail");
    }
    if(method=="GET"&&path=="/me/unread") {
        if(!acc) return http_raw("401 Unauthorized","application/json","{\"n\":0,\"m\":0}");
        const int mcnt = g_store.unread_message_count(user);
        const int ncnt = unread>mcnt ? unread-mcnt : 0;
        return http_raw("200 OK","application/json",
            "{\"n\":"+std::to_string(ncnt)+",\"m\":"+std::to_string(mcnt)+"}");
    }

    // Where nginx sends a /mail/big upload it refused before reading it.
    if(method=="GET"&&path=="/mail/too-large") {
        std::string why = "That file is bigger than you can send.";
        if (!acc || !program_policy_for(user)) why = "Only an admin, or someone an admin allowed, can send programs and large files.";
        if (qs["status"] == "429") why = "Too many uploads at once. Wait a minute, then send it again.";
        else if (!qs["status"].empty() && qs["status"] != "413") why = "It wasn't sent (the site didn't answer). Try again in a moment.";
        return pg("Not sent", "<div class=\"card\"><h1>Not sent</h1><p>" + why + "</p>"
                  "<p><a href=\"/mail\">Back to mail</a></p></div>");
    }

    if(method=="GET"&&path=="/mail") {
        if(!acc) return need_login();
        g_store.mark_notices_read_of_type(user, "message");
        std::string thread = mail_thread_html(user, qs["with"], qs);
        if (!qs["with"].empty() && thread.empty()) {
            thread = "<div class=\"card\"><p class=\"warn\">Mail is friends-only until they accept. "
                     "<a href=\"/search?q="+html_escape(qs["with"])+"\">Find "+html_escape(qs["with"])+"</a></p></div>";
        }
        // Brief 4 item 8 (Brandon 2026-11-11 4:37 PM): the heading matches the nav ("Messages", not "Mail"), and the
        // age-assurance note is one line plus "more" so the conversation starts higher up. .mailpage scopes the layout
        // (list beside the thread on wide screens, one scroll region, composer pinned; see assets/site.css).
        std::string html = "<div class=\"mailpage\"><h1>Messages</h1>"
            "<div class=\"muted mailage\">Direct messages are friends-only for now. "
            "<details class=\"mailmore\"><summary>more</summary>"
            "Open messaging waits on age assurance so a stranger cannot reach a minor. We will not treat a checkbox as age."
            "</details></div>";
        if (qs["skipped"].size()) html += "<p class=\"warn\">Couldn’t include: "+html_escape(qs["skipped"])+
            ". Unknown, blocked, and contact-settings conflicts are skipped — start a new thread with just them if you still want to talk.</p>";
        html += "<div class=\"card mailwidget"+std::string(thread.empty() ? "" : " hasthread")+"\">"+thread+mail_inbox_html(user, acc->id)+"</div></div>";
        // No separate "Messages" app any more (one app), so no "add Messages
        // to your Home Screen" nudge here; mail_install_hint() is unused.
        return pg("Messages", html);
    }
    if(method=="GET"&&path=="/mail/panel") {
        if(!acc) return http_code("401 Unauthorized", "");
        g_store.mark_notices_read_of_type(user, "message");
        std::string thread = mail_thread_html(user, qs["with"], qs);
        std::string html = thread+mail_inbox_html(user, acc->id);
        return http_ok(html);
    }

    if(method=="GET"&&path.rfind("/mail/attachment/",0)==0) {
        if(!acc) return need_login();
        const std::string blob_id = path.substr(17);
        auto found = g_store.find_mail_attachment(user, blob_id);
        if (!found) {
            auto gfound = g_store.find_group_attachment(acc->id, blob_id);
            if (!gfound) return http_raw("404 Not Found", "text/plain; charset=utf-8", "not found");
            return mail_attachment_response(blob_id,
                gfound->attachment_mime.empty() ? "application/octet-stream" : gfound->attachment_mime,
                attachment_name_key(*gfound));
        }
        const std::string other = (found->from == user) ? found->to : found->from;
        // Same gate as the thread view: attachments do not outlive the
        // friendship they were sent inside of. Do not open stranger DMs.
        if (!g_store.are_friends(user, other) || g_store.is_blocked(user, other) || g_store.is_blocked(other, user))
            return http_raw("404 Not Found", "text/plain; charset=utf-8", "not found");
        // (the same bytes sent twice under two names: the download is named after the message the store finds)
        return mail_attachment_response(blob_id, found->attachment_mime.value_or("application/octet-stream"),
                                        attachment_name_key(*found));
    }
    return std::nullopt;
}

std::optional<std::string> mail_routes(Route& r) {
    if (auto o = mail_routes_read(r)) return o;
    if (auto o = mail_routes_group_page(r)) return o;
    if (auto o = mail_routes_send(r)) return o;
    if (auto o = mail_routes_group_post(r)) return o;
    return std::nullopt;
}

}  // namespace liquidgov::site
