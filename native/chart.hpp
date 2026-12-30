#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

// Points, rectangles and the colours of the window, shared by the common part and both shells.
namespace demo {
using std::string;
constexpr double turn = 6.283185307179586;
struct Point { double x,y; };
struct Rect { double x,y,w,h; };
constexpr int ink=0x19243a, muted=0x596982, blue=0x215ac6, paper=0xffffff,
              rule=0xe1e6ef, pane=0xf7f9fc, selected=0xe9effa;
}
