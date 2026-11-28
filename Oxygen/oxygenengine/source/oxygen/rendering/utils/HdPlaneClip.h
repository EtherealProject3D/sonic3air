// Display-only rectangle subtraction. GPL-3.0-or-later, EtherealProject3D 2026.
#pragma once
#include <algorithm>
namespace hdplane {
template<class Rect, class Emit>
void visible(const Rect& rect, const Rect& cut, int plane, Emit emit)
{
    const int x0 = std::max(rect.x, cut.x), y0 = std::max(rect.y, cut.y);
    const int x1 = std::min(rect.x + rect.width, cut.x + cut.width);
    const int y1 = std::min(rect.y + rect.height, cut.y + cut.height);
    auto part = [&](int x, int y, int w, int h) { if (w > 0 && h > 0) emit(Rect(x,y,w,h)); };
    if (plane > 1 || cut.width <= 0 || cut.height <= 0 || x0 >= x1 || y0 >= y1)
        part(rect.x, rect.y, rect.width, rect.height);
    else {
        part(rect.x, rect.y, rect.width, y0 - rect.y);
        part(rect.x, y1, rect.width, rect.y + rect.height - y1);
        part(rect.x, y0, x0 - rect.x, y1 - y0);
        part(x1, y0, rect.x + rect.width - x1, y1 - y0);
    }
}
}
