#pragma once
// laws.hpp: the Laws pages (laws.cpp).
#include "site/common.hpp"


namespace liquidgov::site {

// The mobile design reads the charter as a chaptered, one-screen-at-a-time
// flow ("Chapter 2 of 8 · 6 min", a "You can stop here" closer). The
// design's own 8-title outline had no body text behind it -- the real
// source turned out to be the actual AVND charter document Brandon
// pointed to directly, which already splits into 14 real, numbered
// sections. Used those 14 as-is rather than forcing the design's looser
// 8-title grouping onto text that doesn't actually divide that way.
//
// The charter describes the full Phase 2 civic mechanism (blockchain
// voting, land ledger, sortition courts, donation-based pay) that this
// platform does not implement and isn't claiming to -- but the document
// already says so itself (Section 13: "This initial adoption period
// constitutes Phase 1... Phase 2 does not begin automatically"), which
// is exactly this site's own existing posture elsewhere ("Real
// governmental authority is a later, explicit landslide -- Phase 2").
// Ported the substantive 14 sections verbatim; cut only the document's
// own closing meta paragraphs (a call for a co-builder, a P.S. email
// solicitation) since those are about writing the document, not part of
// its civic content.
struct LawChapter { std::string title; int minutes; std::string body; };
const std::vector<LawChapter>& law_chapters();
std::string laws_body();
std::string laws_chapter_body(size_t n);

}  // namespace liquidgov::site
