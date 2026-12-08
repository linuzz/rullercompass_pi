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

// OpenCPN no Android desenha o overlay com OpenGL ES 2. Não há glBegin,
// GL_QUADS, pilha de matrizes nem GL_CLAMP. O desktop continua no perfil
// de compatibilidade.
#if defined(__OCPN__ANDROID__) || defined(USE_ANDROID_GLES2) || defined(ocpnUSE_GLES)
#define NAVTOOLS_GLES2 1
#include <GLES2/gl2.h>
#else
#include <GL/gl.h>
#endif

namespace navtools {
namespace {

struct Palette {
    wxColour ruler;
    wxColour compass;
    wxColour text;
    wxColour label_bg;
    wxColour halo;
};

// Escala de densidade de tela (Android). Valor inválido volta a 1.0, o desktop.
double SafeScale(double scale) { return std::isfinite(scale) && scale > 0.0 ? scale : 1.0; }

// Pixels inteiros (wxPen, margens, raios): arredonda e nunca fica abaixo de 1.
int ScaledPx(int value, double scale) {
    return std::max(1, static_cast<int>(std::lround(static_cast<double>(value) * SafeScale(scale))));
}

float ScaledWidth(float value, double scale) { return value * static_cast<float>(SafeScale(scale)); }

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

void DrawLabel(wxDC& dc, const wxString& text, int x, int y, const wxFont& font, const Palette& colors,
               double scale) {
    if (text.empty()) {
        return;
    }
    dc.SetFont(font);
    wxCoord width = 0;
    wxCoord height = 0;
    dc.GetTextExtent(text, &width, &height);
    const int pad = ScaledPx(3, scale);
    dc.SetPen(wxPen(colors.text));
    dc.SetBrush(wxBrush(colors.label_bg));
    dc.DrawRoundedRectangle(x, y, width + pad * 2, height + pad * 2, ScaledPx(3, scale));
    dc.SetTextForeground(colors.text);
    dc.SetBackgroundMode(wxTRANSPARENT);
    dc.DrawText(text, x + pad, y + pad);
}

void DrawSegment(wxDC& dc, Vec2 a, Vec2 b, const wxColour& color, const wxColour& halo, double scale) {
    const wxPoint pa(static_cast<int>(std::lround(a.x)), static_cast<int>(std::lround(a.y)));
    const wxPoint pb(static_cast<int>(std::lround(b.x)), static_cast<int>(std::lround(b.y)));
    dc.SetPen(wxPen(halo, ScaledPx(4, scale)));
    dc.DrawLine(pa, pb);
    dc.SetPen(wxPen(color, ScaledPx(2, scale)));
    dc.DrawLine(pa, pb);
}

void DrawCross(wxDC& dc, Vec2 center, const wxColour& color, const wxColour& halo, double scale) {
    const int x = static_cast<int>(std::lround(center.x));
    const int y = static_cast<int>(std::lround(center.y));
    const int arm = ScaledPx(8, scale);
    dc.SetPen(wxPen(halo, ScaledPx(4, scale)));
    dc.DrawLine(x - arm, y, x + arm, y);
    dc.DrawLine(x, y - arm, x, y + arm);
    dc.SetPen(wxPen(color, ScaledPx(2, scale)));
    dc.DrawLine(x - arm, y, x + arm, y);
    dc.DrawLine(x, y - arm, x, y + arm);
}

#if !defined(NAVTOOLS_GLES2)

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

#endif  // helpers GL do desktop; o bitmap do rótulo serve também ao ES 2

struct LabelBitmap {
    int width = 0;
    int height = 0;
    std::vector<unsigned char> rgba;
};

LabelBitmap RasterizeLabel(const wxString& text, const wxFont& font, const Palette& colors, double scale) {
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
    const int pad = ScaledPx(3, scale);

    // No wxQt (Android) o GetTextExtent devolve menos do que o DrawText pinta, e o
    // texto saía cortado ("2 N"). Desenha primeiro num bitmap folgado, procura a
    // tinta de verdade e só então monta a caixinha com o tamanho certo.
    int font_px = font.GetPixelSize().GetHeight();
    if (font_px <= 0) {
        font_px = std::max(1, static_cast<int>(text_h));
    }
    const int big_w = std::max(static_cast<int>(text_w) * 2 + pad * 2, font_px * 4);
    const int big_h = std::max(static_cast<int>(text_h) * 2 + pad * 2, font_px * 4);
    // Região que a tinta ocupa, relativa ao ponto de desenho do texto. Começa na
    // caixa medida; só cresce se houver tinta fora dela (desktop fica igual).
    int ink_x0 = 0;
    int ink_y0 = 0;
    int ink_x1 = static_cast<int>(text_w);
    int ink_y1 = static_cast<int>(text_h);
#if defined(__OCPN__ANDROID__) || defined(__WXQT__)
    {
        wxBitmap big(big_w, big_h, 24);
        dc.SelectObject(big);
        dc.SetBackground(wxBrush(colors.label_bg));
        dc.Clear();
        dc.SetTextForeground(colors.text);
        dc.DrawText(text, pad, pad);
        dc.SelectObject(wxNullBitmap);
        wxImage scan = big.ConvertToImage();
        const unsigned char* px = scan.GetData();
        if (px && scan.GetWidth() == big_w && scan.GetHeight() == big_h) {
            const unsigned char bg_r = colors.label_bg.Red();
            const unsigned char bg_g = colors.label_bg.Green();
            const unsigned char bg_b = colors.label_bg.Blue();
            for (int row = 0; row < big_h; ++row) {
                for (int col = 0; col < big_w; ++col) {
                    const unsigned char* p = px + (static_cast<size_t>(row) * big_w + col) * 3;
                    if (p[0] == bg_r && p[1] == bg_g && p[2] == bg_b) {
                        continue;
                    }
                    ink_x0 = std::min(ink_x0, col - pad);
                    ink_y0 = std::min(ink_y0, row - pad);
                    ink_x1 = std::max(ink_x1, col - pad + 1);
                    ink_y1 = std::max(ink_y1, row - pad + 1);
                }
            }
        }
    }
#else
    (void)big_w;
    (void)big_h;
#endif
    image.width = std::max(1, (ink_x1 - ink_x0) + pad * 2);
    image.height = std::max(1, (ink_y1 - ink_y0) + pad * 2);

    wxBitmap bitmap(image.width, image.height, 24);
    dc.SelectObject(bitmap);
    dc.SetBackground(wxBrush(colors.label_bg));
    dc.Clear();
    dc.SetPen(wxPen(colors.text));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    dc.DrawRoundedRectangle(0, 0, image.width, image.height, ScaledPx(3, scale));
    dc.SetTextForeground(colors.text);
    dc.DrawText(text, pad - ink_x0, pad - ink_y0);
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

#if !defined(NAVTOOLS_GLES2)

void DrawGlLabel(const wxString& text, int x, int y, const wxFont& font, const Palette& colors, double scale) {
    const LabelBitmap image = RasterizeLabel(text, font, colors, scale);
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

#else  // NAVTOOLS_GLES2

struct GlesVertex {
    float x = 0.f;
    float y = 0.f;
    float r = 0.f;
    float g = 0.f;
    float b = 0.f;
    float a = 0.f;
    float s = 0.f;
    float t = 0.f;
};

const char* kGlesVertexShader = R"glsl(
attribute vec2 a_position;
attribute vec4 a_color;
attribute vec2 a_tex;
uniform mat4 u_projection;
varying vec4 v_color;
varying vec2 v_tex;
void main() {
    gl_Position = u_projection * vec4(a_position, 0.0, 1.0);
    v_color = a_color;
    v_tex = a_tex;
}
)glsl";

const char* kGlesFragmentShader = R"glsl(
precision mediump float;
varying vec4 v_color;
varying vec2 v_tex;
uniform sampler2D u_texture;
uniform float u_textured;
void main() {
    if (u_textured > 0.5) {
        gl_FragColor = v_color * texture2D(u_texture, v_tex);
    } else {
        gl_FragColor = v_color;
    }
}
)glsl";

GLuint CompileGlesShader(GLenum type, const char* source) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint GlesProgram() {
    static GLuint program = 0;
    if (program != 0 && glIsProgram(program)) {
        return program;
    }
    program = 0;
    const GLuint vertex = CompileGlesShader(GL_VERTEX_SHADER, kGlesVertexShader);
    const GLuint fragment = CompileGlesShader(GL_FRAGMENT_SHADER, kGlesFragmentShader);
    if (vertex == 0 || fragment == 0) {
        if (vertex) {
            glDeleteShader(vertex);
        }
        if (fragment) {
            glDeleteShader(fragment);
        }
        return 0;
    }
    program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glBindAttribLocation(program, 0, "a_position");
    glBindAttribLocation(program, 1, "a_color");
    glBindAttribLocation(program, 2, "a_tex");
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        glDeleteProgram(program);
        program = 0;
    }
    return program;
}

void OrthoScreen(float* matrix, float width, float height) {
    const float left = 0.f;
    const float right = width;
    const float bottom = height;
    const float top = 0.f;
    const float near_plane = -1.f;
    const float far_plane = 1.f;
    for (int i = 0; i < 16; ++i) {
        matrix[i] = 0.f;
    }
    matrix[0] = 2.f / (right - left);
    matrix[5] = 2.f / (top - bottom);
    matrix[10] = -2.f / (far_plane - near_plane);
    matrix[12] = -(right + left) / (right - left);
    matrix[13] = -(top + bottom) / (top - bottom);
    matrix[14] = -(far_plane + near_plane) / (far_plane - near_plane);
    matrix[15] = 1.f;
}

GlesVertex MakeVertex(float x, float y, const wxColour& color, float alpha, float s, float t) {
    GlesVertex vertex;
    vertex.x = x;
    vertex.y = y;
    vertex.r = color.Red() / 255.f;
    vertex.g = color.Green() / 255.f;
    vertex.b = color.Blue() / 255.f;
    vertex.a = alpha;
    vertex.s = s;
    vertex.t = t;
    return vertex;
}

float InkAlpha(const wxColour& color) { return color == wxColour(255, 255, 255) ? 180.f / 255.f : 230.f / 255.f; }

void PushQuad(std::vector<GlesVertex>& out, Vec2 a, Vec2 b, Vec2 c, Vec2 d, const wxColour& color, float alpha) {
    const GlesVertex va = MakeVertex(static_cast<float>(a.x), static_cast<float>(a.y), color, alpha, 0.f, 0.f);
    const GlesVertex vb = MakeVertex(static_cast<float>(b.x), static_cast<float>(b.y), color, alpha, 0.f, 0.f);
    const GlesVertex vc = MakeVertex(static_cast<float>(c.x), static_cast<float>(c.y), color, alpha, 0.f, 0.f);
    const GlesVertex vd = MakeVertex(static_cast<float>(d.x), static_cast<float>(d.y), color, alpha, 0.f, 0.f);
    out.push_back(va);
    out.push_back(vb);
    out.push_back(vc);
    out.push_back(vb);
    out.push_back(vd);
    out.push_back(vc);
}

void PushStroke(std::vector<GlesVertex>& out, Vec2 a, Vec2 b, const wxColour& color, float width) {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double length = std::hypot(dx, dy);
    if (length < 1e-4 || width <= 0.f) {
        return;
    }
    const double half = static_cast<double>(width) * 0.5;
    const double nx = -dy / length * half;
    const double ny = dx / length * half;
    PushQuad(out, {a.x + nx, a.y + ny}, {a.x - nx, a.y - ny}, {b.x + nx, b.y + ny}, {b.x - nx, b.y - ny}, color,
             InkAlpha(color));
}

void DrawGlesVertices(const std::vector<GlesVertex>& vertices, bool textured) {
    if (vertices.empty()) {
        return;
    }
    const GLint stride = static_cast<GLint>(sizeof(GlesVertex));
    const char* data = reinterpret_cast<const char*>(vertices.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, data);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, data + sizeof(float) * 2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, data + sizeof(float) * 6);
    const GLint textured_location = glGetUniformLocation(GlesProgram(), "u_textured");
    if (textured_location >= 0) {
        glUniform1f(textured_location, textured ? 1.f : 0.f);
    }
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size()));
}

void DrawGlesStroke(Vec2 a, Vec2 b, const wxColour& color, float width) {
    std::vector<GlesVertex> vertices;
    PushStroke(vertices, a, b, color, width);
    DrawGlesVertices(vertices, false);
}

void DrawGlesPolyline(const ScreenPolyline& line, const wxColour& color, float width) {
    if (line.points.size() < 2) {
        return;
    }
    std::vector<GlesVertex> vertices;
    for (size_t i = 1; i < line.points.size(); ++i) {
        PushStroke(vertices, line.points[i - 1], line.points[i], color, width);
    }
    DrawGlesVertices(vertices, false);
}

void DrawGlesPieces(const std::vector<ScreenPolyline>& pieces, const wxColour& color, float halo_width, float ink_width) {
    for (const ScreenPolyline& part : pieces) {
        for (size_t i = 1; i < part.points.size(); ++i) {
            DrawGlesStroke(part.points[i - 1], part.points[i], color, halo_width);
        }
        DrawGlesPolyline(part, color, ink_width);
    }
}

void DrawGlesLabel(const wxString& text, int x, int y, const wxFont& font, const Palette& colors, double scale) {
    const LabelBitmap image = RasterizeLabel(text, font, colors, scale);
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
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
    const GLint texture_location = glGetUniformLocation(GlesProgram(), "u_texture");
    if (texture_location >= 0) {
        glUniform1i(texture_location, 0);
    }
    const int right = x + image.width;
    const int bottom = y + image.height;
    const LabelTexCoord top_left = LabelTextureCoord(LabelScreenCorner::TopLeft);
    const LabelTexCoord top_right = LabelTextureCoord(LabelScreenCorner::TopRight);
    const LabelTexCoord bottom_right = LabelTextureCoord(LabelScreenCorner::BottomRight);
    const LabelTexCoord bottom_left = LabelTextureCoord(LabelScreenCorner::BottomLeft);
    const wxColour white(255, 255, 255);
    std::vector<GlesVertex> vertices;
    auto put = [&](int px, int py, LabelTexCoord uv) {
        vertices.push_back(MakeVertex(static_cast<float>(px), static_cast<float>(py), white, 1.f, uv.s, uv.t));
    };
    // Dois triângulos, a mesma ordem do GL_QUADS do desktop: topo-esquerdo,
    // topo-direito, base-direita, base-esquerda. t = 0 é a primeira linha
    // do wxImage, o topo da caixinha.
    put(x, y, top_left);
    put(right, y, top_right);
    put(right, bottom, bottom_right);
    put(x, y, top_left);
    put(right, bottom, bottom_right);
    put(x, bottom, bottom_left);
    DrawGlesVertices(vertices, true);
    glBindTexture(GL_TEXTURE_2D, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, unpack_alignment);
    glDeleteTextures(1, &texture);
}

class GlesRestore {
public:
    explicit GlesRestore(int width, int height) : m_ready(false) {
        m_program = GlesProgram();
        if (m_program == 0) {
            return;
        }
        glGetIntegerv(GL_CURRENT_PROGRAM, &m_previous_program);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &m_previous_buffer);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &m_previous_texture);
        m_blend = glIsEnabled(GL_BLEND);
        m_depth = glIsEnabled(GL_DEPTH_TEST);
        m_cull = glIsEnabled(GL_CULL_FACE);
        glGetIntegerv(GL_BLEND_SRC_RGB, &m_blend_src);
        glGetIntegerv(GL_BLEND_DST_RGB, &m_blend_dst);
        for (int index = 0; index < 3; ++index) {
            GLint enabled = 0;
            glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &enabled);
            m_attrib[index] = enabled;
        }
        glUseProgram(m_program);
        float projection[16];
        OrthoScreen(projection, static_cast<float>(width), static_cast<float>(height));
        const GLint projection_location = glGetUniformLocation(m_program, "u_projection");
        if (projection_location >= 0) {
            glUniformMatrix4fv(projection_location, 1, GL_FALSE, projection);
        }
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        m_ready = true;
    }

    ~GlesRestore() {
        if (!m_ready) {
            return;
        }
        glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(m_previous_buffer));
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(m_previous_texture));
        for (int index = 0; index < 3; ++index) {
            if (m_attrib[index]) {
                glEnableVertexAttribArray(static_cast<GLuint>(index));
            } else {
                glDisableVertexAttribArray(static_cast<GLuint>(index));
            }
        }
        if (m_blend) {
            glEnable(GL_BLEND);
        } else {
            glDisable(GL_BLEND);
        }
        glBlendFunc(static_cast<GLenum>(m_blend_src), static_cast<GLenum>(m_blend_dst));
        if (m_depth) {
            glEnable(GL_DEPTH_TEST);
        } else {
            glDisable(GL_DEPTH_TEST);
        }
        if (m_cull) {
            glEnable(GL_CULL_FACE);
        } else {
            glDisable(GL_CULL_FACE);
        }
        glUseProgram(static_cast<GLuint>(m_previous_program));
    }

    bool ready() const { return m_ready; }

private:
    bool m_ready = false;
    GLuint m_program = 0;
    GLint m_previous_program = 0;
    GLint m_previous_buffer = 0;
    GLint m_previous_texture = 0;
    GLint m_blend_src = GL_ONE;
    GLint m_blend_dst = GL_ZERO;
    GLboolean m_blend = GL_FALSE;
    GLboolean m_depth = GL_FALSE;
    GLboolean m_cull = GL_FALSE;
    GLint m_attrib[3] = {0, 0, 0};
};

#endif  // NAVTOOLS_GLES2

}  // namespace

void DrawOverlayDC(wxDC& dc, const OverlayModel& model, ChartScheme scheme, const wxFont& font, double scale) {
    const Palette colors = PaletteFor(scheme);
    if (model.compass_visible) {
        for (const ScreenPolyline& part : model.compass_parts) {
            for (size_t i = 1; i < part.points.size(); ++i) {
                DrawSegment(dc, part.points[i - 1], part.points[i], colors.compass, colors.halo, scale);
            }
        }
        if (model.compass_center_on_screen) {
            DrawCross(dc, model.compass_center, colors.compass, colors.halo, scale);
        }
    }
    if (model.ruler_visible) {
        DrawSegment(dc, model.ruler_a, model.ruler_b, colors.ruler, colors.halo, scale);
    }
    if (model.compass_visible) {
        DrawLabel(dc, wxString::FromUTF8(model.compass_label.c_str()), static_cast<int>(std::lround(model.compass_label_px.x)),
                  static_cast<int>(std::lround(model.compass_label_px.y)), font, colors, scale);
    }
    if (model.ruler_visible) {
        DrawLabel(dc, wxString::FromUTF8(model.ruler_label.c_str()), static_cast<int>(std::lround(model.ruler_label_px.x)),
                  static_cast<int>(std::lround(model.ruler_label_px.y)), font, colors, scale);
    }
}

void DrawOverlayGL(const OverlayModel& model, ChartScheme scheme, const wxFont& font, int width, int height, double scale) {
    if (width <= 0 || height <= 0) {
        return;
    }
    const Palette colors = PaletteFor(scheme);
    const float halo_w = ScaledWidth(4.f, scale);
    const float ink_w = ScaledWidth(2.f, scale);
    const double arm = 8.0 * SafeScale(scale);
#if defined(NAVTOOLS_GLES2)
    GlesRestore restore(width, height);
    if (!restore.ready()) {
        return;
    }
#else
    GlRestore restore(width, height);
#endif
    if (model.compass_visible) {
        for (const ScreenPolyline& part : model.compass_parts) {
            for (size_t i = 1; i < part.points.size(); ++i) {
#if defined(NAVTOOLS_GLES2)
                DrawGlesStroke(part.points[i - 1], part.points[i], colors.halo, halo_w);
#else
                GlSegment(part.points[i - 1], part.points[i], colors.halo, halo_w);
#endif
            }
#if defined(NAVTOOLS_GLES2)
            DrawGlesPolyline(part, colors.compass, ink_w);
#else
            GlPolyline(part, colors.compass, ink_w);
#endif
        }
        if (model.compass_center_on_screen) {
            const Vec2 c = model.compass_center;
#if defined(NAVTOOLS_GLES2)
            DrawGlesStroke({c.x - arm, c.y}, {c.x + arm, c.y}, colors.halo, halo_w);
            DrawGlesStroke({c.x, c.y - arm}, {c.x, c.y + arm}, colors.halo, halo_w);
            DrawGlesStroke({c.x - arm, c.y}, {c.x + arm, c.y}, colors.compass, ink_w);
            DrawGlesStroke({c.x, c.y - arm}, {c.x, c.y + arm}, colors.compass, ink_w);
#else
            GlSegment({c.x - arm, c.y}, {c.x + arm, c.y}, colors.halo, halo_w);
            GlSegment({c.x, c.y - arm}, {c.x, c.y + arm}, colors.halo, halo_w);
            GlSegment({c.x - arm, c.y}, {c.x + arm, c.y}, colors.compass, ink_w);
            GlSegment({c.x, c.y - arm}, {c.x, c.y + arm}, colors.compass, ink_w);
#endif
        }
    }
    if (model.ruler_visible) {
#if defined(NAVTOOLS_GLES2)
        DrawGlesStroke(model.ruler_a, model.ruler_b, colors.halo, halo_w);
        DrawGlesStroke(model.ruler_a, model.ruler_b, colors.ruler, ink_w);
#else
        GlSegment(model.ruler_a, model.ruler_b, colors.halo, halo_w);
        GlSegment(model.ruler_a, model.ruler_b, colors.ruler, ink_w);
#endif
    }
    if (model.compass_visible) {
#if defined(NAVTOOLS_GLES2)
        DrawGlesLabel(wxString::FromUTF8(model.compass_label.c_str()), static_cast<int>(std::lround(model.compass_label_px.x)),
                      static_cast<int>(std::lround(model.compass_label_px.y)), font, colors, scale);
#else
        DrawGlLabel(wxString::FromUTF8(model.compass_label.c_str()), static_cast<int>(std::lround(model.compass_label_px.x)),
                    static_cast<int>(std::lround(model.compass_label_px.y)), font, colors, scale);
#endif
    }
    if (model.ruler_visible) {
#if defined(NAVTOOLS_GLES2)
        DrawGlesLabel(wxString::FromUTF8(model.ruler_label.c_str()), static_cast<int>(std::lround(model.ruler_label_px.x)),
                      static_cast<int>(std::lround(model.ruler_label_px.y)), font, colors, scale);
#else
        DrawGlLabel(wxString::FromUTF8(model.ruler_label.c_str()), static_cast<int>(std::lround(model.ruler_label_px.x)),
                    static_cast<int>(std::lround(model.ruler_label_px.y)), font, colors, scale);
#endif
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

void DrawPieces(wxDC& dc, const std::vector<ScreenPolyline>& pieces, const wxColour& color, const wxColour& halo,
                double scale) {
    for (const ScreenPolyline& part : pieces) {
        for (size_t i = 1; i < part.points.size(); ++i) {
            DrawSegment(dc, part.points[i - 1], part.points[i], color, halo, scale);
        }
    }
}

}  // namespace

void DrawPencilDC(wxDC& dc, const PencilDraw& draw, ChartScheme scheme, const wxFont& font, double scale) {
    if (draw.empty()) {
        return;
    }
    const Palette colors = PaletteFromPencil(PencilPaletteFor(PencilSchemeFor(scheme)));
    DrawPieces(dc, draw.solid, colors.ruler, colors.halo, scale);
    DrawPieces(dc, draw.dashed, colors.ruler, colors.halo, scale);
    for (const PencilDrawLabel& label : draw.labels) {
        DrawLabel(dc, wxString::FromUTF8(label.text.c_str()), static_cast<int>(std::lround(label.px.x)),
                  static_cast<int>(std::lround(label.px.y)), font, colors, scale);
    }
}

void DrawPencilGL(const PencilDraw& draw, ChartScheme scheme, const wxFont& font, int width, int height,
                  double scale) {
    if (draw.empty() || width <= 0 || height <= 0) {
        return;
    }
    const Palette colors = PaletteFromPencil(PencilPaletteFor(PencilSchemeFor(scheme)));
#if defined(NAVTOOLS_GLES2)
    GlesRestore restore(width, height);
    if (!restore.ready()) {
        return;
    }
    // O halo e o traço usam a mesma tinta cinza. O tracejado já chega partido
    // em pedaços, como no DC: cada pedaço vira um quad no ES 2.
    DrawGlesPieces(draw.solid, colors.halo, ScaledWidth(3.f, scale), 0.f);
    DrawGlesPieces(draw.solid, colors.ruler, 0.f, ScaledWidth(1.6f, scale));
    DrawGlesPieces(draw.dashed, colors.halo, ScaledWidth(3.f, scale), 0.f);
    DrawGlesPieces(draw.dashed, colors.ruler, 0.f, ScaledWidth(1.6f, scale));
    for (const PencilDrawLabel& label : draw.labels) {
        DrawGlesLabel(wxString::FromUTF8(label.text.c_str()), static_cast<int>(std::lround(label.px.x)),
                      static_cast<int>(std::lround(label.px.y)), font, colors, scale);
    }
#else
    GlRestore restore(width, height);
    auto stroke = [&](const std::vector<ScreenPolyline>& pieces) {
        for (const ScreenPolyline& part : pieces) {
            for (size_t i = 1; i < part.points.size(); ++i) {
                GlSegment(part.points[i - 1], part.points[i], colors.halo, ScaledWidth(3.f, scale));
            }
            GlPolyline(part, colors.ruler, ScaledWidth(1.6f, scale));
        }
    };
    stroke(draw.solid);
    stroke(draw.dashed);
    for (const PencilDrawLabel& label : draw.labels) {
        DrawGlLabel(wxString::FromUTF8(label.text.c_str()), static_cast<int>(std::lround(label.px.x)),
                    static_cast<int>(std::lround(label.px.y)), font, colors, scale);
    }
#endif
}

namespace {

wxColour SelectionInk(ChartScheme scheme) {
    switch (scheme) {
        case ChartScheme::Night:
            return wxColour(176, 214, 240);
        case ChartScheme::Dusk:
            return wxColour(198, 220, 236);
        case ChartScheme::Day:
        default:
            return wxColour(16, 98, 186);
    }
}

wxColour SelectionHalo(ChartScheme scheme) {
    return scheme == ChartScheme::Day ? wxColour(255, 255, 255) : wxColour(0, 0, 0);
}

bool SelectionVisible(RectD rect) { return rect.Width() > 0.5 && rect.Height() > 0.5; }

}  // namespace

void DrawSelectionBoxDC(wxDC& dc, RectD rect, ChartScheme scheme, double scale) {
    if (!SelectionVisible(rect)) {
        return;
    }
    const wxPoint corner(static_cast<int>(std::lround(rect.xmin)), static_cast<int>(std::lround(rect.ymin)));
    const wxSize size(std::max(1, static_cast<int>(std::lround(rect.Width()))),
                      std::max(1, static_cast<int>(std::lround(rect.Height()))));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    dc.SetPen(wxPen(SelectionHalo(scheme), ScaledPx(3, scale)));
    dc.DrawRectangle(corner, size);
    dc.SetPen(wxPen(SelectionInk(scheme), ScaledPx(1, scale)));
    dc.DrawRectangle(corner, size);
}

void DrawSelectionBoxGL(RectD rect, ChartScheme scheme, int width, int height, double scale) {
    if (!SelectionVisible(rect) || width <= 0 || height <= 0) {
        return;
    }
    const Vec2 a{rect.xmin, rect.ymin};
    const Vec2 b{rect.xmax, rect.ymin};
    const Vec2 c{rect.xmax, rect.ymax};
    const Vec2 d{rect.xmin, rect.ymax};
    const wxColour halo = SelectionHalo(scheme);
    const wxColour ink = SelectionInk(scheme);
    const float halo_w = ScaledWidth(3.f, scale);
    const float ink_w = ScaledWidth(1.4f, scale);
#if defined(NAVTOOLS_GLES2)
    GlesRestore restore(width, height);
    if (!restore.ready()) {
        return;
    }
    DrawGlesStroke(a, b, halo, halo_w);
    DrawGlesStroke(b, c, halo, halo_w);
    DrawGlesStroke(c, d, halo, halo_w);
    DrawGlesStroke(d, a, halo, halo_w);
    DrawGlesStroke(a, b, ink, ink_w);
    DrawGlesStroke(b, c, ink, ink_w);
    DrawGlesStroke(c, d, ink, ink_w);
    DrawGlesStroke(d, a, ink, ink_w);
#else
    GlRestore restore(width, height);
    GlSegment(a, b, halo, halo_w);
    GlSegment(b, c, halo, halo_w);
    GlSegment(c, d, halo, halo_w);
    GlSegment(d, a, halo, halo_w);
    GlSegment(a, b, ink, ink_w);
    GlSegment(b, c, ink, ink_w);
    GlSegment(c, d, ink, ink_w);
    GlSegment(d, a, ink, ink_w);
#endif
}

}  // namespace navtools
