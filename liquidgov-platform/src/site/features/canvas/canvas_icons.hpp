#pragma once
// canvas_icons.hpp: the drawing tool's toolbar icons (canvas_icons.cpp), one SVG string each.
#include "site/common.hpp"

namespace liquidgov::site {

struct CanvasIcons {
    std::string copy, cut, paste, crop, layer, pen, marker, spray, smudge, eraser, line, rect, circle, bucket, select, text, highlight, dial, resizeGrip, glow, mirror, fillShape;
};

// Builds the icon set. Pure text out; called once per page build.
CanvasIcons canvas_icons();

}  // namespace liquidgov::site
