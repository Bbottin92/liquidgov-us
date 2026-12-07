// mail_group_post_routes.cpp: posting inside a group conversation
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

std::optional<std::string> mail_routes_group_post(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="POST"&&path.rfind("/mail/g/",0)==0) {
        if(!acc) return need_login();
        std::string rest = path.substr(8);
        auto slash = rest.find('/');
        const std::string id_str = (slash==std::string::npos) ? rest : rest.substr(0,slash);
        const std::string action = (slash==std::string::npos) ? std::string() : rest.substr(slash+1);
        ConversationId conv_id = 0;
        try { conv_id = std::stoull(id_str); } catch(...) { return http_redir("/mail"); }
        auto conv = g_store.get_conversation(conv_id);
        if (!conv || !conv->is_group) return http_redir("/mail");
        const ConversationMember* self_member = nullptr;
        for (auto& m : conv->members) if (m.account == acc->id) self_member = &m;
        const std::string base = "/mail/g/"+id_str;

        if (action=="accept") {
            if (!self_member) return http_redir("/mail");
            accept_invite(g_store, acc->id, conv_id);
            return http_redir(base);
        }
        if (action=="leave") {
            if (!self_member) return http_redir("/mail");
            leave_conversation(g_store, acc->id, conv_id); // Pending "decline" and Active "leave" alike; never notified
            return http_redir("/mail");
        }
        // Everything below requires being an Active member.
        if (!self_member || self_member->state != MemberState::Active) return http_redir("/mail");

        if (action=="invite") {
            const auto who = trim_ws(parse_form(body)["who"]);
            auto found = g_store.find_by_username(who);
            bool refuse = !found || g_store.is_blocked(user, who) || g_store.is_blocked(who, user);
            if (!refuse) {
                auto r = add_member(g_store, g_social_graph, acc->id, found->id, conv_id);
                refuse = r.error != MessengerError::None;
                if (!refuse) {
                    auto pr = g_store.prefs_of(found->username);
                    if (pr.notify_message) g_store.add_notice(found->username, "mail_group", user, id_str);
                }
            }
            return http_redir(refuse ? (base+"?err=invite") : base);
        }
        if (action=="title") {
            auto title = trim_ws(parse_form(body)["title"]);
            if (title.size() > 80) title.resize(80);
            conv->title = title;
            g_store.save_conversation(*conv);
            return http_redir(base);
        }
        if (action=="send") {
            auto hdr_end = req.find("\r\n\r\n");
            std::string hdrs = hdr_end==std::string::npos ? req : req.substr(0, hdr_end);
            std::string ctype = header_value(hdrs, "Content-Type");
            std::string text;
            if (ctype.find("multipart/form-data") != std::string::npos) {
                text = multipart_field(ctype, body, "text");
            } else {
                text = parse_form(body)["text"];
            }
            const MailUpload up = take_mail_upload(ctype, body); // releases the body
            text = trim_ws(text);
            if (text.size()>2000) text.resize(2000);
            std::optional<std::string> blob_id, mime;
            std::string download_name;
            if (up.file && !up.file->empty()) {
                const std::string code = ingest_mail_attachment(user, up, blob_id, mime, download_name);
                if (!code.empty()) return http_redir(base+"?err="+code);
            }
            if (!text.empty() || blob_id) {
                auto sent = send_message(g_store, acc->id, conv_id, text);
                if (sent.message_id && !text.empty())
                    notice_pains(user, text, "gmsg:" + std::to_string(*sent.message_id));
                if (sent.message_id && blob_id) {
                    auto msg = g_store.get_message(*sent.message_id);
                    if (msg) {
                        msg->attachment_blob_id = *blob_id;
                        msg->attachment_mime = mime.value_or("");
                        g_store.update_message(*msg);
                        if (!download_name.empty()) // named once the message exists (review 2026-10-27)
                            g_store.set_attachment_name(attachment_name_key(*msg), download_name);
                    }
                } else if (blob_id) {
                    g_blobs.release(*blob_id); // not sent (left the group, blocked...): don't keep up to 100 MB for nothing
                }
            }
            return http_redir(base);
        }
        if (action.rfind("message/",0)==0) {
            const std::string mrest = action.substr(8);
            const auto mslash = mrest.find('/');
            if (mslash==std::string::npos) return http_redir(base);
            MessageId msg_id = 0;
            try { msg_id = std::stoull(mrest.substr(0,mslash)); } catch(...) { return http_redir(base); }
            const std::string mact = mrest.substr(mslash+1);
            if (mact=="edit") {
                auto text = trim_ws(parse_form(body)["text"]);
                if (!text.empty()) {
                    if (text.size()>2000) text.resize(2000);
                    edit_message(g_store, acc->id, msg_id, text);
                }
            } else if (mact=="delete") {
                delete_message(g_store, acc->id, msg_id, /*for_everyone=*/true);
            }
            return http_redir(base);
        }
        return http_redir(base);
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
