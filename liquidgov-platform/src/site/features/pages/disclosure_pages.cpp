// disclosure_pages.cpp: the three plain disclosure pages: who holds control (/control), what we keep (/privacy), how this association works (/terms).
#include "site/features/pages/disclosure_pages.hpp"
#include "site/core/html.hpp"
#include "site/ui/shell.hpp"

namespace liquidgov::site {

std::string control_body() {
    return "<h1>Who holds control</h1>"
           "<p class=\"lede\">Genesis operators run the machines and say so in public.</p>"
           "<div class=\"card\"><p><strong>Operator of this copy:</strong> Brandon Bottin.</p>"
           "<p><strong>As of:</strong> September 2026.</p>"
           "<p>That name is a disclosure of who can change this software and this store today. "
           "It is not an office. It is not a claim that the association already governs anyone.</p>"
           "<p class=\"warn\">Control of the website is meant to end when a working election exists among enrolled citizens. "
           "Governmental authority is a later landslide, not this page.</p>"
           "<p class=\"muted\">This is a Beta build of the association’s door — some of what's described here is still being built.</p></div>"
           "<div class=\"card\"><p class=\"eyebrow\">Who runs this</p>"
           "<table class=\"record\">"
           "<tr><td>This site</td><td>Held by one person. Temporary, and replaced the moment there is anything to replace it with.</td></tr>"
           "<tr><td>Your account</td><td>A platform account. Not a citizen identity, not a vote, not standing.</td></tr>"
           "<tr><td>Elections</td><td>None held. Real authority would come later, from a working election.</td></tr>"
           "<tr><td>Your data</td><td>The phone number itself is not kept &mdash; only a fingerprint, so a deleted account cannot immediately reopen under the same number. "
           "Sign in to <a href=\"/login?next=/export\">export</a> or delete from Settings.</td></tr>"
           "</table></div>"
           "<div class=\"card\"><p class=\"eyebrow\">Voting</p><h3>Nothing is awaiting your vote.</h3>"
           "<p class=\"muted\">No election has been held. This exists so the mechanism is testable, not "
           "because anyone here holds a seat.</p>"
           "<p class=\"muted\">Your account is a platform account. It is not a citizen identity and it "
           "casts no vote.</p>"
           "<p><a href=\"/login?next=/proposals\">Proposals</a> are an unofficial straw poll any member can open or vote on, "
           "explicitly not a binding vote. Sign in to see them.</p></div>";
}

// Honest, short, and already true of the live site. Not a lawyer's privacy
// policy — the same facts /control already names, on their own page so
// a shared link and a footer have somewhere to land. /about is the
// operator disclosure; /terms is how the association works.
std::string privacy_body() {
    return "<h1>What we keep</h1>"
           "<p class=\"lede\">Not a government. A platform account is not a citizen identity.</p>"
           "<div class=\"card\"><h2>Sign-in</h2>"
           "<p>Username and password. A phone is bound at signup so a deleted account cannot immediately reopen under the same number. "
           "The number itself is not kept &mdash; only a fingerprint.</p>"
           "<p>A session cookie (<code>lg_session</code>) keeps you signed in.</p></div>"
           "<div class=\"card\"><h2>What you put here</h2>"
           "<p>Posts, mail, and drawings stay until you delete them, or until an operator removes spam. "
           "Messages on this copy are stored so the operator can read them. " // Brandon 2026-11-11 decision 5
           "Friends are mutual accept. A block hides you from that person on civic pages.</p>"
           "<p>Sign in to <a href=\"/login?next=/export\">export</a> or delete from <a href=\"/login?next=/settings\">Settings</a>.</p></div>"
           "<p class=\"muted\">The operator of this copy is named on <a href=\"/control\">who holds control</a>.</p>";
}

std::string terms_body() {
    return "<h1>How this association works</h1>"
           "<p class=\"lede\">LiquidGov.US is a voluntary association. Three rules hold: do not steal, do not damage, do not deprive of liberty.</p>"
           "<div class=\"card\">"
           "<p>Nothing here is a government. Nothing here binds you unless you chose it. "
           "Proposals are an unofficial straw poll, not a binding vote. No election has been held.</p>"
           "<p>Your account is a platform account, not a citizen identity, not a vote, and not standing.</p>"
           "<p>The operator can change this software and this store today. That is disclosed on "
           "<a href=\"/control\">who holds control</a>. It is not an office.</p>"
           "</div>"
           "<p class=\"muted\"><a href=\"/laws\">The three laws</a> · <a href=\"/privacy\">What we keep</a></p>";
}

}  // namespace liquidgov::site
