// remember_link.cpp: the header's remEMBERer logo link. Its one job is this link; the header (shell.cpp) only places it.
// Brandon 2026-12-06: "why isnt there a remEMBERer logo/link/button at the top of the page near the LiquidGov.US?"
#include "site/ui/remember_link.hpp"

namespace liquidgov::site {

std::string remember_header_link() {
    return "<a class=\"rembrand\" href=\"/remember\" title=\"remEMBERer, the Windows app\" "
           "style=\"display:inline-flex;align-items:center;flex-shrink:0\">"
           "<img src=\"/assets/remember-logo.png\" alt=\"remEMBERer\" width=\"76\" height=\"20\" "
           "style=\"height:20px;width:auto;display:block\"></a>";
}

}  // namespace liquidgov::site
