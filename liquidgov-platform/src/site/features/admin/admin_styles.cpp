// admin_styles.cpp: the admin preview page and profile styles
#include "site/features/admin/admin.hpp"
#include "site/core/adapters_store.hpp"
#include "site/core/text.hpp"
#include "site/core/html.hpp"
#include "site/core/http.hpp"
#include "site/features/mail/mail_attachments.hpp"
#include "site/features/preview/preview.hpp"

namespace liquidgov::site {

// One profile style taken down by an operator (Brandon 2026-11-12, style library), archived like a deleted proposal:
// same <store>.moderation.jsonl, with its CSS, use count and reports; the take-down is refused if the archive can't
// be written. Copies people made stay in their own Profile CSS.
bool archive_deleted_style(const ProfileStyle& s, const std::string& by) {
    std::string line = "{\"deleted_by\":\"" + json_escape(by) + "\",\"deleted_at\":" + std::to_string(std::time(nullptr)) +
        ",\"kind\":\"style\",\"id\":" + std::to_string(s.id) + ",\"author\":\"" + json_escape(s.author) +
        "\",\"ts\":" + std::to_string(s.created_at) + ",\"name\":\"" + json_escape(s.name) + "\",\"css\":\"" +
        json_escape(s.css) + "\",\"uses\":" + std::to_string(g_store.style_use_count(s.id)) + ",\"reports\":[";
    bool first = true;
    for (const auto& r : g_store.style_reports(s.id)) {
        line += std::string(first ? "" : ",") + "{\"by\":\"" + json_escape(r.reporter) + "\",\"ts\":" +
                std::to_string(r.at) + ",\"reason\":\"" + json_escape(r.reason) + "\"}";
        first = false;
    }
    line += "]}\n";
    const std::string path = std::string(store_path_from_env()) + ".moderation.jsonl";
    std::ofstream out(path, std::ios::app | std::ios::binary);
    if (!out) {
        std::cerr << "moderation archive not writable: " << path << "\n";
        return false;
    }
    out << line;
    out.flush();
    return static_cast<bool>(out);
}

// Every style in the library, reported ones first (most reports first), then newest. The preview is the same
// sandboxed iframe /styles shows, so a hostile style can't reach this page either.
// The link preview card (Brandon 2026-11-16: "i just want to be able to change the preview label thing myself from the
// admin controls page"): what Facebook, X, Slack and others draw when someone shares a liquidgov.us link.
std::string admin_preview_page(const std::string& done) {
    static const std::pair<const char*, const char*> kMsgs[] = {
        {"saved", "Saved."}, {"image", "Picture saved."}, {"imagegone", "Picture removed: the built-in picture is back."},
        {"reset", "Reset: the built-in preview is back."}, {"type", "That file is not a JPEG or PNG picture."},
        {"size", "That picture is over 2 MB."}, {"noimage", "Choose a picture first."}, {"write", "Could not save (the server could not write the file)."}};
    std::string html = admin_header() + admin_nav("preview");
    for (const auto& m : kMsgs)
        if (done == m.first) html += "<p class=\"muted\" role=\"status\">" + std::string(m.second) + "</p>";
    const SitePreview p = site_preview();
    const std::string title = p.title.empty() ? "(the page's own title) \xE2\x80\x94 LiquidGov.US" : p.title;
    const std::string desc = p.description.empty() ? preview_builtin_description() : p.description;
    const std::string img = p.image_mime.empty() ? "/assets/og-image-v4.jpg" : "/preview-image?v=" + p.image_version;
    html += "<div class=\"card\"><h2>Link preview</h2>"
            "<p class=\"muted\">What Facebook, X, Slack and the like show when someone shares a liquidgov.us link. "
            "Leave a field blank to keep the built-in one. Those sites keep what they have already seen for a while; "
            "after a change, their own debugger tools can fetch it again.</p>"
            "<h3>How it looks now</h3>"
            "<div style=\"max-width:30rem;border:1px solid var(--rule,#ccc);border-radius:10px;overflow:hidden\">"
            "<img src=\"" + html_escape(img) + "\" alt=\"\" style=\"display:block;width:100%;aspect-ratio:1200/630;object-fit:cover\">"
            "<div style=\"padding:.6rem .8rem\"><div class=\"muted\" style=\"font-size:.75rem\">LIQUIDGOV.US</div>"
            "<strong>" + html_escape(title) + "</strong>"
            "<div class=\"muted\" style=\"font-size:.9rem;margin-top:.2rem\">" + html_escape(desc) + "</div></div></div></div>"
            "<div class=\"card\"><h3>Words</h3>"
            "<form method=\"POST\" action=\"/admin/preview\">"
            "<label>Title (up to 120 characters; blank = each page's own title)</label>"
            "<input name=\"title\" maxlength=\"120\" value=\"" + html_escape(p.title) + "\">"
            "<label>Description (up to 300 characters; blank = the built-in line)</label>"
            "<textarea name=\"description\" rows=\"3\" maxlength=\"300\">" + html_escape(p.description) + "</textarea>"
            "<div class=\"row\" style=\"margin-top:.5rem\"><button>Save the words</button></div></form></div>"
            "<div class=\"card\"><h3>Picture</h3>"
            "<p class=\"muted\">1200 \xC3\x97 630 pixels works best. JPEG or PNG, up to 2 MB.</p>"
            "<form method=\"POST\" action=\"/admin/preview/image\" enctype=\"multipart/form-data\">"
            "<input type=\"file\" name=\"image\" accept=\"image/jpeg,image/png\">"
            "<div class=\"row\" style=\"margin-top:.5rem\"><button>Upload the picture</button></div></form>"
            + (p.image_mime.empty() ? std::string() :
               "<form method=\"POST\" action=\"/admin/preview/image-remove\" style=\"margin-top:.5rem\">"
               "<button class=\"ghost\">Remove the picture (use the built-in one)</button></form>") +
            "</div>"
            "<div class=\"card\"><form method=\"POST\" action=\"/admin/preview/reset\">"
            "<button class=\"ghost\">Reset everything to the built-in preview</button></form></div>";
    return html;
}

std::string admin_styles_page(const std::string& msg) {
    std::string html = admin_header() + admin_nav("styles");
    if (!msg.empty()) html += "<p class=\"muted\" role=\"status\">" + html_escape(msg) + "</p>";
    auto all = g_store.styles();
    if (all.empty()) {
        html += "<p class=\"empty\">No styles in the library.</p>";
        return html;
    }
    std::stable_sort(all.begin(), all.end(), [](const ProfileStyle& a, const ProfileStyle& b) {
        return g_store.style_reports(a.id).size() > g_store.style_reports(b.id).size();
    });
    html += "<p class=\"muted\">Reported first. Take down keeps a copy (CSS and reports) in the moderation archive "
            "on the server and removes the style from the library; copies people already made stay theirs. Dismiss "
            "clears the reports and keeps the style.</p><div class=\"lg-style-grid\">";
    for (const auto& s : all) {
        const std::string id = std::to_string(s.id);
        auto reps = g_store.style_reports(s.id);
        html += "<article class=\"card lg-style-card\" id=\"style-" + id + "\">"
                "<iframe class=\"lg-style-preview\" sandbox src=\"/styles/" + id + "/preview\" loading=\"lazy\" "
                "referrerpolicy=\"no-referrer\" tabindex=\"-1\" title=\"Preview of " + html_escape(s.name) + "\"></iframe>"
                "<h3 class=\"lg-style-name\">" + html_escape(s.name) + "</h3>"
                "<p class=\"muted\">#" + id + " by <a href=\"/u/" + html_escape(s.author) + "\">" + html_escape(s.author) +
                "</a> &middot; " + html_escape(fmt_time(s.created_at)) + " &middot; " +
                std::to_string(g_store.style_use_count(s.id)) + (g_store.style_use_count(s.id) == 1 ? " use" : " uses") + "</p>";
        if (!reps.empty()) {
            html += "<p><strong>" + std::to_string(reps.size()) + (reps.size() == 1 ? " report" : " reports") +
                    "</strong></p><ul class=\"plain\">";
            for (const auto& r : reps)
                html += "<li><a href=\"/u/" + html_escape(r.reporter) + "\">" + html_escape(r.reporter) + "</a>: " +
                        (r.reason.empty() ? "<span class=\"muted\">(no reason given)</span>" : html_escape(r.reason)) + "</li>";
            html += "</ul>";
        }
        html += "<details><summary>CSS</summary><pre style=\"white-space:pre-wrap;overflow-wrap:anywhere\">" +
                html_escape(s.css) + "</pre></details><div class=\"row\">"
                "<form class=\"inline\" method=\"POST\" action=\"/admin/styles/takedown\" "
                "onsubmit=\"return confirm('Take this style down? A copy is kept in the moderation archive.');\">"
                "<input type=\"hidden\" name=\"id\" value=\"" + id + "\"><button class=\"danger\" type=\"submit\">Take down</button></form>";
        if (!reps.empty())
            html += "<form class=\"inline\" method=\"POST\" action=\"/admin/styles/dismiss\">"
                    "<input type=\"hidden\" name=\"id\" value=\"" + id + "\"><button class=\"ghost\" type=\"submit\">Dismiss reports</button></form>";
        html += "</div></article>";
    }
    html += "</div>";
    return html;
}

// One deleted comment, archived like a deleted proposal (same <store>.moderation.jsonl; refused if unwritable).
bool archive_deleted_comment(const char* on, std::uint64_t id, std::uint64_t parent, const std::string& author,
                             std::int64_t ts, const std::string& text, const std::string& by) {
    const std::string line = "{\"deleted_by\":\"" + json_escape(by) + "\",\"deleted_at\":" + std::to_string(std::time(nullptr)) +
        ",\"comment_on\":\"" + on + "\",\"comment_id\":" + std::to_string(id) + ",\"parent_id\":" + std::to_string(parent) +
        ",\"author\":\"" + json_escape(author) + "\",\"ts\":" + std::to_string(ts) + ",\"text\":\"" + json_escape(text) + "\"}\n";
    const std::string path = std::string(store_path_from_env()) + ".moderation.jsonl";
    std::ofstream out(path, std::ios::app | std::ios::binary);
    if (!out) {
        std::cerr << "moderation archive not writable: " << path << "\n";
        return false;
    }
    out << line;
    out.flush();
    return static_cast<bool>(out);
}

}  // namespace liquidgov::site
