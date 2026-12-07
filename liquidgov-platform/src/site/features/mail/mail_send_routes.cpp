// mail_send_routes.cpp: sending a message and creating a group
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

std::optional<std::string> mail_routes_send(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="POST"&&path=="/mail") {
        if(!acc) return need_login();
        auto hdr_end = req.find("\r\n\r\n");
        std::string hdrs = hdr_end==std::string::npos ? req : req.substr(0, hdr_end);
        std::string ctype = header_value(hdrs, "Content-Type");
        std::string to, text;
        if (ctype.find("multipart/form-data") != std::string::npos) {
            to = multipart_field(ctype, body, "to");
            text = multipart_field(ctype, body, "text");
        } else {
            auto f = parse_form(body);
            to = f["to"]; text = f["text"];
        }
        const MailUpload up = take_mail_upload(ctype, body); // releases the body
        if(text.size()>2000) text.resize(2000);
        // Do not open stranger DMs: friends-only, both directions unblocked,
        // exactly as before attachments existed.
        if(to.empty() || !g_store.are_friends(user,to) || g_store.is_blocked(user,to) || g_store.is_blocked(to,user))
            return http_redir("/mail?with="+to+"&err=notfriends");

        std::optional<std::string> blob_id, mime;
        std::string download_name;
        if (up.file && !up.file->empty()) {
            const std::string code = ingest_mail_attachment(user, up, blob_id, mime, download_name);
            if (!code.empty()) return http_redir("/mail?with="+to+"&err="+code);
        }
        if (!text.empty() || blob_id) {
            g_store.add_mail(user,to,text,blob_id,mime);
            if (!text.empty()) {
                const auto thread = g_store.mail_with(user, to);
                for (auto it = thread.rbegin(); it != thread.rend(); ++it) {
                    if (it->from == user && it->text == text) {
                        notice_pains(user, text, "mail:" + std::to_string(it->ts) + ":" + to);
                        break;
                    }
                }
            }
            if (!download_name.empty()) { // named once the message exists (review 2026-10-27)
                const auto thread = g_store.mail_with(user, to);
                for (auto it = thread.rbegin(); it != thread.rend(); ++it)
                    if (it->from == user && it->attachment_blob_id == blob_id) {
                        g_store.set_attachment_name(attachment_name_key(*it), download_name);
                        break;
                    }
            }
        }
        return http_redir("/mail?with="+to);
    }

    if(method=="POST"&&path=="/mail/group/new") {
        if(!acc) return need_login();
        auto form = parse_form(body);
        const auto who = form["who"];
        auto title = trim_ws(form["title"]);
        if (title.size() > 80) title.resize(80);
        std::vector<AccountId> invitees;
        std::vector<std::string> skipped;
        std::string cur;
        auto flush_tok = [&]() {
            const auto name = trim_ws(cur);
            cur.clear();
            if (name.empty() || name == user) return;
            auto found = g_store.find_by_username(name);
            if (!found || g_store.is_blocked(user, name) || g_store.is_blocked(name, user)) {
                skipped.push_back(name);
                return;
            }
            for (auto id : invitees) if (id == found->id) return;
            invitees.push_back(found->id);
        };
        for (char c : who) {
            if (c==','||c==' '||c=='\t'||c=='\n'||c=='\r') flush_tok();
            else cur += c;
        }
        flush_tok();
        auto result = create_conversation(g_store, g_social_graph, acc->id, invitees, /*is_group=*/true);
        auto conv = g_store.get_conversation(*result.conversation_id);
        if (conv && !title.empty()) {
            conv->title = title;
            g_store.save_conversation(*conv);
        }
        if (conv) {
            std::set<AccountId> kept;
            for (auto& m : conv->members) kept.insert(m.account);
            for (auto id : invitees) {
                if (!kept.count(id)) {
                    if (auto a = g_store.find_by_id(id)) skipped.push_back(a->username);
                } else if (auto a = g_store.find_by_id(id)) {
                    auto pr = g_store.prefs_of(a->username);
                    if (pr.notify_message) g_store.add_notice(a->username, "mail_group", user, std::to_string(conv->id));
                }
            }
        }
        std::string loc = "/mail/g/"+std::to_string(*result.conversation_id);
        if (!skipped.empty()) {
            loc += "?skipped=";
            for (size_t i=0;i<skipped.size();++i) {
                if (i) loc += ",";
                loc += url_encode(skipped[i]);
            }
        }
        return http_redir(loc);
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
