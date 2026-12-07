// mail_group_page_routes.cpp: a group conversation page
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

std::optional<std::string> mail_routes_group_page(Route& r) {
    LG_ROUTE_LOCALS(r)
    if(method=="GET"&&path.rfind("/mail/g/",0)==0) {
        if(!acc) return need_login();
        ConversationId conv_id = 0;
        try { conv_id = std::stoull(path.substr(8)); } catch(...) { conv_id = 0; }
        auto conv = conv_id ? g_store.get_conversation(conv_id) : std::nullopt;
        const ConversationMember* self_member = nullptr;
        if (conv) for (auto& m : conv->members) if (m.account == acc->id) self_member = &m;
        if (!conv || !conv->is_group || !self_member)
            return http_code("404 Not Found", wrap("Not found", user, unread, "<div class=\"card\"><p>No such group.</p></div>"));
        g_store.mark_thread_read(user, "g:" + std::to_string(conv_id));
        const std::string base = "/mail/g/" + std::to_string(conv_id);
        const bool active = self_member->state == MemberState::Active;

        std::string html = "<p><a href=\"/mail\">\xE2\x86\x90 Mail</a></p>"
            "<h1>"+html_escape(group_label(*conv, acc->id))+"</h1>"
            "<p class=\"muted\">Platform group conversation. Not an AVND locality.</p>";
        if (qs["err"]=="invite") html += "<p class=\"warn\">Couldn’t add them — conflicts with someone’s contact settings. "
            "Start a new thread with just them if you still want to talk.</p>";
        if (!qs["skipped"].empty()) html += "<p class=\"warn\">Couldn’t include: "+html_escape(qs["skipped"])+". "
            "Unknown, blocked, and contact-settings conflicts are skipped.</p>";
        if (qs["err"]!="invite") html += mail_attachment_error_html(qs["err"], user);

        if (!active) {
            html += "<div class=\"mailpending\"><p><strong>Waiting for you to join.</strong> "
                    "You can’t send until you accept. Declining is never announced to the room.</p>"
                    "<form method=\"POST\" action=\""+base+"/accept\"><button>Accept</button></form>"
                    "<form method=\"POST\" action=\""+base+"/leave\"><button class=\"ghost\">Decline</button></form></div>";
        }

        html += "<div class=\"card\">";
        auto msgs = g_store.messages_in(conv_id);
        html += "<div class=\"msglist\" id=\"msglist\" style=\"max-height:none\">";
        bool any = false;
        for (auto& m : msgs) {
            if (m.deletion==DeletionState::DeletedForSender && m.sender==acc->id) continue;
            any = true;
            const bool mine = m.sender==acc->id;
            html += "<div class=\"msg "+std::string(mine?"mine":"theirs")+"\"><div class=\"bubble\">";
            if (!mine) html += "<strong>"+html_escape(display_name_for(m.sender))+"</strong> ";
            if (m.deletion==DeletionState::DeletedForEveryone) {
                html += "<em class=\"muted\">Message deleted.</em>";
            } else {
                if (!m.text.empty()) html += html_escape(m.text);
                if (!m.attachment_blob_id.empty())
                    html += mail_attachment_html(m.attachment_blob_id, m.attachment_mime, attachment_name_key(m),
                                                 display_name_for(m.sender), mine);
                if (m.edited_at>0) html += "<span class=\"muted\"> (edited)</span>";
            }
            html += "<span class=\"bubtime\">"+html_escape(fmt_time(m.sent_at))+"</span></div></div>";
        }
        if (!any) html += "<p class=\"empty\">No messages yet.</p>";
        html += "</div>";
        if (active) {
            html += "<form method=\"POST\" action=\""+base+"/send\" enctype=\"multipart/form-data\" class=\"mailcomposer\" id=\"mailcomposer\""
                    + std::string(kComposerOnSubmit) + ">"
                    "<div class=\"row\" style=\"align-items:flex-end;gap:.4rem;flex-wrap:nowrap\">"
                    "<textarea name=\"text\" id=\"mailtext\" maxlength=\"2000\" rows=\"2\" placeholder=\"Message\" "
                    "style=\"flex:1;min-width:0;min-height:44px;resize:vertical\"></textarea>"
                    "<label class=\"mailattbtn\" title=\"Attach a file\">"
                    + mail_file_input_html(user, "/mail/big/g/" + std::to_string(conv_id) + "/send") +
                    "<span aria-hidden=\"true\">\xF0\x9F\x93\x8E</span></label>"
                    "<button type=\"submit\">Send</button></div>"
                    + std::string(kComposerFileLine) +
                    // no instructions under the box (Brandon 2026-11-15: "it shouldnt say that you can send programs or
                    // have instructions. everyone gets how it works already ... plus its half untrue")
                    "</form>";
        }
        html += "</div>";

        html += "<details class=\"card\"><summary>Members</summary><ul class=\"plain\">";
        for (auto& m : conv->members) {
            html += "<li>"+html_escape(display_name_for(m.account))+
                    (m.state==MemberState::Pending?" <span class=\"muted\">invited \xE2\x80\x94 not in yet</span>":"")+"</li>";
        }
        html += "</ul>";
        if (active) {
            html += "<form method=\"POST\" action=\""+base+"/invite\"><label>Invite</label>"
                    "<div class=\"row\"><input name=\"who\" required autocomplete=\"off\"><button>Invite</button></div></form>"
                    "<form method=\"POST\" action=\""+base+"/title\" class=\"mailnewgroup\">"
                    "<label>Group name</label><input name=\"title\" maxlength=\"80\" value=\""+html_escape(conv->title)+"\">"
                    "<button class=\"ghost\">Save name</button></form>"
                    "<form method=\"POST\" action=\""+base+"/leave\" onsubmit=\"return confirm('Leave this group? You will not be told if others stay.');\">"
                    "<button class=\"ghost\">Leave group</button></form>";
        }
        html += "</details>"
            "<script>(function(){"
            "var list=document.getElementById('msglist');if(list)list.scrollTop=list.scrollHeight;"
            "var form=document.getElementById('mailcomposer'),ta=document.getElementById('mailtext');"
            "if(!form||!ta)return;"
            "ta.addEventListener('keydown',function(e){"
            "if(e.key==='Enter'&&!e.shiftKey){e.preventDefault();form.requestSubmit();}"
            "});"
            "})();</script>";
        return pg("Group", html);
    }
    return std::nullopt;
}

}  // namespace liquidgov::site
