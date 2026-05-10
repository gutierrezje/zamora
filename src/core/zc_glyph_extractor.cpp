#include "zc/zc_glyph_extractor.h"

#include <CoreText/CoreText.h>

namespace zc {

namespace {
struct PathWalkContext {
    GlyphOutline& outline;
    Point2D current_point{};
    Point2D contour_start{};
};

void subdivideCubic(Point2D p0, Point2D c0, Point2D c1, Point2D p1, 
    std::vector<QuadBezier>& out, float tolerance = 0.5F, int depth = 0) {
    Point2D mid_ctrl = {
        ((3.0F * (c0.x + c1.x)) - p0.x - p1.x) / 4.0F,
        ((3.0F * (c0.y + c1.y)) - p0.y - p1.y) / 4.0F,
    };

    float err = std::max(
        std::abs(c0.x - mid_ctrl.x) + std::abs(c0.y - mid_ctrl.y),
        std::abs(c1.x - mid_ctrl.x) + std::abs(c1.y - mid_ctrl.y)
    );

    if (err <= tolerance || depth >= 4) {
        out.emplace_back(p0, mid_ctrl, p1);
        return;
    }

    // De Casteljau's algorithm
    Point2D m01 = { (p0.x + c0.x) * 0.5F, (p0.y + c0.y) * 0.5F };
    Point2D m12 = { (c0.x + c1.x) * 0.5F, (c0.y + c1.y) * 0.5F };
    Point2D m23 = { (c1.x + p1.x) * 0.5F, (c1.y + p1.y) * 0.5F };
    
    Point2D m012 = { (m01.x + m12.x) * 0.5F, (m01.y + m12.y) * 0.5F };
    Point2D m123 = { (m12.x + m23.x) * 0.5F, (m12.y + m23.y) * 0.5F };
    Point2D split = { (m012.x + m123.x) * 0.5F, (m012.y + m123.y) * 0.5F };

    subdivideCubic(p0, m01, m012, split, out, tolerance, depth + 1);
    subdivideCubic(split, m123, m23, p1, out, tolerance, depth + 1);
}
} // namespace

GlyphResult extract_glyph(std::string_view font_name, double font_size,
                                                      char32_t codepoint) {
    // Fetch the font from the system
    CFStringRef font_name_ref = CFStringCreateWithCString(nullptr, font_name.data(), kCFStringEncodingUTF8);
    CTFontRef font = CTFontCreateWithName(font_name_ref, font_size, nullptr);
    CFRelease(font_name_ref);
    
    if (font == nullptr) {
        return std::unexpected(GlyphError::FontNotFound);
    }

    // char32_t is UTF-32; CTFontGetGlyphsForCharacters wants UTF-16 (UniChar).
    // Codepoints <= U+FFFF map 1:1. Above U+FFFF requires a surrogate pair.
    UniChar utf16[2]{};
    CFIndex char_count = 0;
    if (codepoint <= 0xFFFFU) {
        utf16[0] = static_cast<UniChar>(codepoint);
        char_count = 1;
    } else {
        // Encode as surrogate pair
        const char32_t v = codepoint - 0x10000U;
        utf16[0] = static_cast<UniChar>(0xD800U + (v >> 10U));
        utf16[1] = static_cast<UniChar>(0xDC00U + (v & 0x3FFU));
        char_count = 2;
    }

    // Map the codepoint to a glyph
    CGGlyph glyph = 0;
    bool chars_mapped = CTFontGetGlyphsForCharacters(font, utf16, &glyph, char_count);

    if (!chars_mapped || glyph == 0) {
        CFRelease(font);
        return std::unexpected(GlyphError::GlyphNotInFont);
    }

    // TODO: CTFontCreatePathForGlyph → CGPathApply → populate segments
    CGSize advance{};
    CTFontGetAdvancesForGlyphs(font, kCTFontOrientationHorizontal, &glyph, &advance, 1);

    GlyphOutline glyph_outline;
    glyph_outline.glyph_id = glyph;
    glyph_outline.metrics.advance_width = static_cast<float>(advance.width);
    glyph_outline.metrics.ascent = static_cast<float>(CTFontGetAscent(font));
    glyph_outline.metrics.descent = static_cast<float>(CTFontGetDescent(font));

    CGPathRef glyph_path = CTFontCreatePathForGlyph(font, glyph, nullptr);
    CFRelease(font);
    // Glyph exists but has no outline (e.g. space)
    if (glyph_path == nullptr) {
        return glyph_outline;
    }

    PathWalkContext ctx{
        .outline = glyph_outline, 
        .current_point = {},
        .contour_start = {}
    }; 

    CGPathApply(glyph_path, &ctx, [](void *info, const CGPathElement *element) {
        auto* ctx = static_cast<PathWalkContext*>(info);
        auto& outline = ctx->outline;
        auto& curr = ctx->current_point;
        
        auto ptFromCG = [](CGPoint p) {
            return Point2D{.x = static_cast<float>(p.x), .y = static_cast<float>(p.y)};
        };
        
        switch (element->type) {
            case kCGPathElementMoveToPoint: {
                curr = ptFromCG(element->points[0]);
                ctx->contour_start = curr;
                outline.contours.emplace_back();
                break;
            }

            case kCGPathElementAddLineToPoint: {
                Point2D end = ptFromCG(element->points[0]);
                QuadBezier bez{};
                bez.p0 = curr;
                bez.p1 = {(curr.x + end.x) * 0.5F, (curr.y + end.y) * 0.5F};
                bez.p2 = end;
                curr = end;
                outline.contours.back().segments.push_back(bez);
                break;
            }

            case kCGPathElementAddQuadCurveToPoint: {
                QuadBezier bez{};
                bez.p0 = curr;
                bez.p1 = ptFromCG(element->points[0]);
                bez.p2 = ptFromCG(element->points[1]);
                curr = bez.p2;
                outline.contours.back().segments.push_back(bez);
                break;
            }
            case kCGPathElementAddCurveToPoint: {
                Point2D c1 = ptFromCG(element->points[0]);
                Point2D c2 = ptFromCG(element->points[1]);
                Point2D end = ptFromCG(element->points[2]);
                subdivideCubic(curr, c1, c2, end, outline.contours.back().segments);
                curr = end;
                break;
            }

            case kCGPathElementCloseSubpath: {
                if (!isNear(curr, ctx->contour_start)) {
                    Point2D end = ctx->contour_start;
                    outline.contours.back().segments.push_back({
                        .p0 = curr, 
                        .p1 = {(curr.x + end.x) * 0.5F, (curr.y + end.y) * 0.5F},
                        .p2 = end
                    });
                }
                curr = ctx->contour_start;
                break;
            }
        }
    });

    CGPathRelease(glyph_path);
    
    return glyph_outline;
}

GlyphBatch extract_glyphs(std::string_view font_name, double font_size, std::span<const char32_t> codepoints) {
    std::vector<std::optional<GlyphOutline>> results;
    results.reserve(codepoints.size());

    for (const char32_t codepoint : codepoints) {
        GlyphResult glyph = extract_glyph(font_name, font_size, codepoint);
        if (glyph.has_value()) {
            results.push_back(std::move(*glyph));
        } else {
            if (glyph.error() == GlyphError::FontNotFound) {
                return std::unexpected(glyph.error());
            }
            results.push_back(std::nullopt); // GlyphNotInFont
        }
    }
    return results;
}

} // namespace zc
