#pragma once

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "zc_math.h"

namespace zc {

// Point2D is defined in zc_math.h

struct QuadBezier {
    Point2D p0, p1, p2;
};

struct Contour {
    std::vector<QuadBezier> segments;
};

struct GlyphMetrics {
    float advance_width{};
    float ascent{};
    float descent{};
};

struct GlyphOutline {
    uint32_t glyph_id{};
    GlyphMetrics metrics{};
    std::vector<Contour> contours;
};

enum class GlyphError : uint8_t {
    FontNotFound,   // CTFontCreateWithName returned null or a substituted font
    GlyphNotInFont, // codepoint has no glyph in the given font
    // Note: glyphs with no outline (space, ZWJ, color emoji) return a valid
    // GlyphOutline with empty contours — they are NOT an error.
};

using GlyphResult = std::expected<GlyphOutline, GlyphError>;
// Batch: error = font-level failure; nullopt element = codepoint not in font.
using GlyphBatch = std::expected<std::vector<std::optional<GlyphOutline>>, GlyphError>;

/// Extract the outline of a single glyph from a font.
GlyphResult extract_glyph(std::string_view font_name, double font_size, char32_t codepoint);

/// Extract outlines for a range of codepoints.
/// Per-glyph errors are propagated individually in the returned vector.
GlyphBatch extract_glyphs(std::string_view font_name, double font_size,
                          std::span<const char32_t> codepoints);

} // namespace zc
