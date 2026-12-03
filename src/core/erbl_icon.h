#pragma once

// Raster do símbolo ERBL (IMO MSC.1/Circ.1609) usado no ícone do Plugin
// Manager (GetPlugInBitmap) e no fallback de InsertPlugInTool. O traço é o
// mesmo de data/toolbar.svg. O fundo fica com cobertura 0: esse bitmap não
// passa por BuildPluginIcon. A barra usa os SVG, com chapa opaca.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace navtools {

inline constexpr int kErblIconSize = 32;

namespace erbl_detail {

struct Pt {
    double x = 0;
    double y = 0;
};

struct Seg {
    Pt a;
    Pt b;
};

inline void FlattenQuad(std::vector<Seg>& out, Pt a, Pt c, Pt b) {
    struct Item {
        Pt a;
        Pt c;
        Pt b;
        int depth;
    };
    Item stack[48];
    int count = 0;
    stack[count++] = {a, c, b, 0};
    while (count > 0) {
        const Item item = stack[--count];
        const double dx = item.b.x - item.a.x;
        const double dy = item.b.y - item.a.y;
        const double length = std::hypot(dx, dy);
        const double cross = std::fabs((item.c.x - item.a.x) * dy - (item.c.y - item.a.y) * dx);
        const double flat = length < 1e-6 ? std::hypot(item.c.x - item.a.x, item.c.y - item.a.y) : cross / length;
        if (flat < 0.18 || item.depth >= 8 || count > 40) {
            out.push_back({item.a, item.b});
            continue;
        }
        const Pt p01{(item.a.x + item.c.x) / 2.0, (item.a.y + item.c.y) / 2.0};
        const Pt p12{(item.c.x + item.b.x) / 2.0, (item.c.y + item.b.y) / 2.0};
        const Pt mid{(p01.x + p12.x) / 2.0, (p01.y + p12.y) / 2.0};
        stack[count++] = {mid, p12, item.b, item.depth + 1};
        stack[count++] = {item.a, p01, mid, item.depth + 1};
    }
}

inline std::vector<Seg> ErblSegments() {
    constexpr char kPath[] =
#include "../erbl_path.inc"
        ;
    std::vector<Seg> segments;
    const char* cursor = kPath;
    char command = 0;
    Pt current;
    Pt start;
    bool have_start = false;
    auto skip = [&] {
        while (*cursor == ' ' || *cursor == '\n' || *cursor == '\t' || *cursor == ',') {
            ++cursor;
        }
    };
    auto number = [&](double& value) {
        skip();
        if (*cursor == '\0') {
            return false;
        }
        char* end = nullptr;
        value = std::strtod(cursor, &end);
        if (end == cursor) {
            return false;
        }
        cursor = end;
        return true;
    };
    while (*cursor != '\0') {
        skip();
        if (*cursor == '\0') {
            break;
        }
        if ((*cursor >= 'A' && *cursor <= 'Z') || (*cursor >= 'a' && *cursor <= 'z')) {
            command = *cursor++;
        } else if (command == 0) {
            break;
        }
        if (command == 'Z' || command == 'z') {
            if (have_start && (std::fabs(current.x - start.x) > 1e-6 || std::fabs(current.y - start.y) > 1e-6)) {
                segments.push_back({current, start});
            }
            current = start;
            continue;
        }
        double n1 = 0;
        double n2 = 0;
        double n3 = 0;
        double n4 = 0;
        if (command == 'M') {
            if (!number(n1) || !number(n2)) {
                break;
            }
            current = {n1, n2};
            start = current;
            have_start = true;
            command = 'L';
            continue;
        }
        if (command == 'L') {
            if (!number(n1) || !number(n2)) {
                break;
            }
            const Pt next{n1, n2};
            segments.push_back({current, next});
            current = next;
            continue;
        }
        if (command == 'H') {
            if (!number(n1)) {
                break;
            }
            const Pt next{n1, current.y};
            segments.push_back({current, next});
            current = next;
            continue;
        }
        if (command == 'V') {
            if (!number(n1)) {
                break;
            }
            const Pt next{current.x, n1};
            segments.push_back({current, next});
            current = next;
            continue;
        }
        if (command == 'Q') {
            if (!number(n1) || !number(n2) || !number(n3) || !number(n4)) {
                break;
            }
            const Pt control{n1, n2};
            const Pt next{n3, n4};
            FlattenQuad(segments, current, control, next);
            current = next;
            continue;
        }
        break;
    }
    return segments;
}

}  // namespace erbl_detail

// Cobertura 0..255, linha a linha, kErblIconSize por kErblIconSize.
// 0 é transparente. O miolo das letras fica coberto; o retângulo em volta não.
inline void RasterErblIcon(unsigned char coverage[kErblIconSize * kErblIconSize]) {
    constexpr int kSuper = 4;
    constexpr int kHigh = kErblIconSize * kSuper;
    const std::vector<erbl_detail::Seg> segments = erbl_detail::ErblSegments();
    std::vector<unsigned char> mask(static_cast<std::size_t>(kHigh * kHigh), 0);
    for (int y = 0; y < kHigh; ++y) {
        const double sample_y = (static_cast<double>(y) + 0.5) / static_cast<double>(kSuper);
        struct Hit {
            double x;
            int dir;
        };
        std::vector<Hit> hits;
        hits.reserve(segments.size());
        for (const erbl_detail::Seg& segment : segments) {
            const double y0 = segment.a.y;
            const double y1 = segment.b.y;
            const bool down = y0 <= sample_y && y1 > sample_y;
            const bool up = y1 <= sample_y && y0 > sample_y;
            if (!down && !up) {
                continue;
            }
            const double t = (sample_y - y0) / (y1 - y0);
            hits.push_back({segment.a.x + t * (segment.b.x - segment.a.x), y1 > y0 ? 1 : -1});
        }
        std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.x < b.x; });
        int winding = 0;
        std::size_t index = 0;
        unsigned char* row = mask.data() + static_cast<std::size_t>(y * kHigh);
        for (int x = 0; x < kHigh; ++x) {
            const double sample_x = (static_cast<double>(x) + 0.5) / static_cast<double>(kSuper);
            while (index < hits.size() && hits[index].x <= sample_x) {
                winding += hits[index].dir;
                ++index;
            }
            row[x] = winding != 0 ? 1 : 0;
        }
    }
    for (int y = 0; y < kErblIconSize; ++y) {
        for (int x = 0; x < kErblIconSize; ++x) {
            int covered = 0;
            for (int sy = 0; sy < kSuper; ++sy) {
                const unsigned char* row = mask.data() + static_cast<std::size_t>((y * kSuper + sy) * kHigh + x * kSuper);
                for (int sx = 0; sx < kSuper; ++sx) {
                    covered += row[sx];
                }
            }
            coverage[y * kErblIconSize + x] =
                static_cast<unsigned char>(covered * 255 / (kSuper * kSuper));
        }
    }
}

}  // namespace navtools
