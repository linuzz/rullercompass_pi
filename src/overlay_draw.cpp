#include "overlay_draw.h"

#include "label_texture.h"

#include <wx/bitmap.h>
#include <wx/dcmemory.h>
#include <wx/image.h>

#include <algorithm>
#include <cmath>
#include <vector>

#if defined(__WXMSW__)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// windows.h redefine DrawText como DrawTextW; o wxDC volta a ter DrawText.
#include <wx/msw/winundef.h>
#endif
#include <GL/gl.h>

namespace navtools {
namespace {

struct Palette {
    wxColour ruler;
    wxColour compass;
    wxColour text;
    wxColour label_bg;
    wxColour halo;
};

Palette PaletteFor(ChartScheme scheme) {
    switch (scheme) {
        case ChartScheme::Night:
            return {wxColour(230, 72, 72), wxColour(255, 120, 120), wxColour(255, 214, 214), wxColour(48, 8, 8),
                    wxColour(0, 0, 0)};
        case ChartScheme::Dusk:
            return {wxColour(232, 154, 64), wxColour(126, 176, 214), wxColour(255, 236, 214), wxColour(42, 32, 22),
                    wxColour(0, 0, 0)};
        case ChartScheme::Day:
        default:
            return {wxColour(196, 98, 12), wxColour(14, 96, 176), wxColour(28, 32, 36), wxColour(255, 250, 242),
                    wxColour(255, 255, 255)};
    }
}

void DrawLabel(wxDC& dc, const wxString& text, int x, int y, const wxFont& font, const Palette& colors) {
    if (text.empty()) {
        return;
    }
    dc.SetFont(font);
    wxCoord width = 0;
    wxCoord height = 0;
    dc.GetTextExtent(text, &width, &height);
    const int pad = 3;
    dc.SetPen(wxPen(colors.text));
    dc.SetBrush(wxBrush(colors.label_bg));
    dc.DrawRoundedRectangle(x, y, width + pad * 2, height + pad * 2, 3);
    dc.SetTextForeground(colors.text);
    dc.SetBackgroundMode(wxTRANSPARENT);
    dc.DrawText(text, x + pad, y + pad);
}

void DrawSegment(wxDC& dc, Vec2 a, Vec2 b, const wxColour& color, const wxColour& halo) {
    const wxPoint pa(static_cast<int>(std::lround(a.x)), static_cast<int>(std::lround(a.y)));
    const wxPoint pb(static_cast<int>(std::lround(b.x)), static_cast<int>(std::lround(b.y)));
    dc.SetPen(wxPen(halo, 4));
    dc.DrawLine(pa, pb);
    dc.SetPen(wxPen(color, 2));
    dc.DrawLine(pa, pb);
}

void DrawCross(wxDC& dc, Vec2 center, const wxColour& color, const wxColour& halo) {
    const int x = static_cast<int>(std::lround(center.x));
    const int y = static_cast<int>(std::lround(center.y));
    const int arm = 8;
    dc.SetPen(wxPen(halo, 4));
    dc.DrawLine(x - arm, y, x + arm, y);
    dc.DrawLine(x, y - arm, x, y + arm);
    dc.SetPen(wxPen(color, 2));
    dc.DrawLine(x - arm, y, x + arm, y);
    dc.DrawLine(x, y - arm, x, y + arm);
}

void GlVertex(Vec2 point) { glVertex2d(point.x, point.y); }

void GlSegment(Vec2 a, Vec2 b, const wxColour& color, float width) {
    glLineWidth(width);
    glColor4ub(color.Red(), color.Green(), color.Blue(), color == wxColour(255, 255, 255) ? 180 : 230);
    glBegin(GL_LINES);
    GlVertex(a);
    GlVertex(b);
    glEnd();
}

void GlPolyline(const ScreenPolyline& line, const wxColour& color, float width) {
    if (line.points.size() < 2) {
        return;
    }
    glLineWidth(width);
    glColor4ub(color.Red(), color.Green(), color.Blue(), 230);
    glBegin(GL_LINE_STRIP);
    for (const Vec2& point : line.points) {
        GlVertex(point);
    }
    glEnd();
}

struct LabelBitmap {
    int width = 0;
    int height = 0;
    std::vector<unsigned char> rgba;
};

LabelBitmap RasterizeLabel(const wxString& text, const wxFont& font, const Palette& colors) {
    LabelBitmap image;
    if (text.empty()) {
        return image;
    }
    wxBitmap probe(8, 8, 24);
    wxMemoryDC dc(probe);
    dc.SetFont(font);
    wxCoord text_w = 0;
    wxCoord text_h = 0;
    dc.GetTextExtent(text, &text_w, &text_h);
    dc.SelectObject(wxNullBitmap);
    const int pad = 3;
    image.width = std::max(1, static_cast<int>(text_w) + pad * 2);
    image.height = std::max(1, static_cast<int>(text_h) + pad * 2);

    wxBitmap bitmap(image.width, image.height, 24);
    dc.SelectObject(bitmap);
    dc.SetBackground(wxBrush(colors.label_bg));
    dc.Clear();
    dc.SetPen(wxPen(colors.text));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    dc.DrawRoundedRectangle(0, 0, image.width, image.height, 3);
    dc.SetTextForeground(colors.text);
    dc.DrawText(text, pad, pad);
    dc.SelectObject(wxNullBitmap);

    wxImage raw = bitmap.ConvertToImage();
    const unsigned char* rgb = raw.GetData();
    if (!rgb) {
        image.width = 0;
        image.height = 0;
        return image;
    }
    image.rgba.resize(static_cast<size_t>(image.width * image.height * 4));
    for (int i = 0; i < image.width * image.height; ++i) {
        image.rgba[static_cast<size_t>(i * 4)] = rgb[i * 3];
        image.rgba[static_cast<size_t>(i * 4 + 1)] = rgb[i * 3 + 1];
        image.rgba[static_cast<size_t>(i * 4 + 2)] = rgb[i * 3 + 2];
        image.rgba[static_cast<size_t>(i * 4 + 3)] = 235;
    }
    return image;
}

void DrawGlLabel(const wxString& text, int x, int y, const wxFont& font, const Palette& colors) {
    const LabelBitmap image = RasterizeLabel(text, font, colors);
    if (image.width <= 0 || image.rgba.empty()) {
        return;
    }
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    GLint unpack_alignment = 4;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpack_alignment);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
    glEnable(GL_TEXTURE_2D);
    glColor4ub(255, 255, 255, 255);
    // (x, y) é o topo-esquerdo da caixinha. A primeira linha do wxImage fica em
    // t = 0, então o topo da tela amostra t = 0. Ver LabelTextureCoord.
    const int right = x + image.width;
    const int bottom = y + image.height;
    const LabelTexCoord top_left = LabelTextureCoord(LabelScreenCorner::TopLeft);
    const LabelTexCoord top_right = LabelTextureCoord(LabelScreenCorner::TopRight);
    const LabelTexCoord bottom_right = LabelTextureCoord(LabelScreenCorner::BottomRight);
    const LabelTexCoord bottom_left = LabelTextureCoord(LabelScreenCorner::BottomLeft);
    glBegin(GL_QUADS);
    glTexCoord2f(top_left.s, top_left.t);
    glVertex2i(x, y);
    glTexCoord2f(top_right.s, top_right.t);
    glVertex2i(right, y);
    glTexCoord2f(bottom_right.s, bottom_right.t);
    glVertex2i(right, bottom);
    glTexCoord2f(bottom_left.s, bottom_left.t);
    glVertex2i(x, bottom);
    glEnd();
    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, unpack_alignment);
    glDeleteTextures(1, &texture);
}

class GlRestore {
public:
    GlRestore(int width, int height) {
        glPushAttrib(GL_ENABLE_BIT | GL_LINE_BIT | GL_COLOR_BUFFER_BIT | GL_TEXTURE_BIT | GL_CURRENT_BIT |
                     GL_TRANSFORM_BIT);
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        glOrtho(0, width, height, 0, -1, 1);
        // Uma matriz de textura deixada pelo OpenCPN voltaria a inverter o T.
        glMatrixMode(GL_TEXTURE);
        glPushMatrix();
        glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_LIGHTING);
        glDisable(GL_TEXTURE_2D);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_LINE_SMOOTH);
        glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    }

    ~GlRestore() {
        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();
        glMatrixMode(GL_TEXTURE);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glPopAttrib();
    }
};

}  // namespace

void DrawOverlayDC(wxDC& dc, const OverlayModel& model, ChartScheme scheme, const wxFont& font) {
    const Palette colors = PaletteFor(scheme);
    if (model.compass_visible) {
        for (const ScreenPolyline& part : model.compass_parts) {
            for (size_t i = 1; i < part.points.size(); ++i) {
                DrawSegment(dc, part.points[i - 1], part.points[i], colors.compass, colors.halo);
            }
        }
        if (model.compass_center_on_screen) {
            DrawCross(dc, model.compass_center, colors.compass, colors.halo);
        }
    }
    if (model.ruler_visible) {
        DrawSegment(dc, model.ruler_a, model.ruler_b, colors.ruler, colors.halo);
    }
    if (model.compass_visible) {
        DrawLabel(dc, wxString::FromUTF8(model.compass_label.c_str()), static_cast<int>(std::lround(model.compass_label_px.x)),
                  static_cast<int>(std::lround(model.compass_label_px.y)), font, colors);
    }
    if (model.ruler_visible) {
        DrawLabel(dc, wxString::FromUTF8(model.ruler_label.c_str()), static_cast<int>(std::lround(model.ruler_label_px.x)),
                  static_cast<int>(std::lround(model.ruler_label_px.y)), font, colors);
    }
}

void DrawOverlayGL(const OverlayModel& model, ChartScheme scheme, const wxFont& font, int width, int height) {
    if (width <= 0 || height <= 0) {
        return;
    }
    const Palette colors = PaletteFor(scheme);
    GlRestore restore(width, height);
    if (model.compass_visible) {
        for (const ScreenPolyline& part : model.compass_parts) {
            for (size_t i = 1; i < part.points.size(); ++i) {
                GlSegment(part.points[i - 1], part.points[i], colors.halo, 4.f);
            }
            GlPolyline(part, colors.compass, 2.f);
        }
        if (model.compass_center_on_screen) {
            const Vec2 c = model.compass_center;
            GlSegment({c.x - 8, c.y}, {c.x + 8, c.y}, colors.halo, 4.f);
            GlSegment({c.x, c.y - 8}, {c.x, c.y + 8}, colors.halo, 4.f);
            GlSegment({c.x - 8, c.y}, {c.x + 8, c.y}, colors.compass, 2.f);
            GlSegment({c.x, c.y - 8}, {c.x, c.y + 8}, colors.compass, 2.f);
        }
    }
    if (model.ruler_visible) {
        GlSegment(model.ruler_a, model.ruler_b, colors.halo, 4.f);
        GlSegment(model.ruler_a, model.ruler_b, colors.ruler, 2.f);
    }
    if (model.compass_visible) {
        DrawGlLabel(wxString::FromUTF8(model.compass_label.c_str()), static_cast<int>(std::lround(model.compass_label_px.x)),
                    static_cast<int>(std::lround(model.compass_label_px.y)), font, colors);
    }
    if (model.ruler_visible) {
        DrawGlLabel(wxString::FromUTF8(model.ruler_label.c_str()), static_cast<int>(std::lround(model.ruler_label_px.x)),
                    static_cast<int>(std::lround(model.ruler_label_px.y)), font, colors);
    }
}

namespace {

PencilScheme PencilSchemeFor(ChartScheme scheme) {
    switch (scheme) {
        case ChartScheme::Night:
            return PencilScheme::Night;
        case ChartScheme::Dusk:
            return PencilScheme::Dusk;
        case ChartScheme::Day:
        default:
            return PencilScheme::Day;
    }
}

wxColour RgbColour(PencilRgb color) { return wxColour(color.r, color.g, color.b); }

Palette PaletteFromPencil(const PencilPalette& pencil) {
    const wxColour ink = RgbColour(pencil.ink);
    return {ink, ink, RgbColour(pencil.text), RgbColour(pencil.label_bg), RgbColour(pencil.halo)};
}

void DrawPieces(wxDC& dc, const std::vector<ScreenPolyline>& pieces, const wxColour& color, const wxColour& halo) {
    for (const ScreenPolyline& part : pieces) {
        for (size_t i = 1; i < part.points.size(); ++i) {
            DrawSegment(dc, part.points[i - 1], part.points[i], color, halo);
        }
    }
}

}  // namespace

void DrawPencilDC(wxDC& dc, const PencilDraw& draw, ChartScheme scheme, const wxFont& font) {
    if (draw.empty()) {
        return;
    }
    const Palette colors = PaletteFromPencil(PencilPaletteFor(PencilSchemeFor(scheme)));
    DrawPieces(dc, draw.solid, colors.ruler, colors.halo);
    DrawPieces(dc, draw.dashed, colors.ruler, colors.halo);
    for (const PencilDrawLabel& label : draw.labels) {
        DrawLabel(dc, wxString::FromUTF8(label.text.c_str()), static_cast<int>(std::lround(label.px.x)),
                  static_cast<int>(std::lround(label.px.y)), font, colors);
    }
}

void DrawPencilGL(const PencilDraw& draw, ChartScheme scheme, const wxFont& font, int width, int height) {
    if (draw.empty() || width <= 0 || height <= 0) {
        return;
    }
    const Palette colors = PaletteFromPencil(PencilPaletteFor(PencilSchemeFor(scheme)));
    GlRestore restore(width, height);
    auto stroke = [&](const std::vector<ScreenPolyline>& pieces) {
        for (const ScreenPolyline& part : pieces) {
            for (size_t i = 1; i < part.points.size(); ++i) {
                GlSegment(part.points[i - 1], part.points[i], colors.halo, 3.f);
            }
            GlPolyline(part, colors.ruler, 1.6f);
        }
    };
    stroke(draw.solid);
    stroke(draw.dashed);
    for (const PencilDrawLabel& label : draw.labels) {
        DrawGlLabel(wxString::FromUTF8(label.text.c_str()), static_cast<int>(std::lround(label.px.x)),
                    static_cast<int>(std::lround(label.px.y)), font, colors);
    }
}

}  // namespace navtools
