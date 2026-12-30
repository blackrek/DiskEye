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
// Every colour of the window has a light and a dark value, and `dark` tells which one is on.
inline bool dark=false;
struct Tint { int day,night; operator int()const{return dark?night:day;} };
constexpr Tint
    // The ground: the window, its bars, lines and frames, a button and a row under the pointer.
    paper{0xffffff,0x171c25}, pane{0xf7f9fc,0x1d2430}, rule{0xe1e6ef,0x303a4a}, edge{0xc3d3f0,0x44639c},
    selected{0xe9effa,0x26344f}, lit{0xd3e5ff,0x2a4066}, bubble{0x19243a,0x36445c},
    // Words: usual, less important, switched off, what can be pressed, and the same under the pointer.
    ink{0x19243a,0xe3e8f1}, muted{0x596982,0x9aa7bb}, faint{0xb4bfcf,0x566275}, blue{0x215ac6,0x86aeff}, deep{0x1648ab,0xabc6ff},
    violet{0x7841c0,0xbd9bf2}, amber{0xaa5213,0xf0a35e}, red{0xb82442,0xff8fa3},
    // Under white words and signs.
    solid{0x215ac6,0x2f66d8}, deepSolid{0x1648ab,0x3b70e0}, idle{0x8a97ab,0x5d6a80}, green{0x1b8a5a,0x25875b},
    danger{0xb82442,0xb8344f}, deepDanger{0x9c1a36,0xc23c58},
    // Under red words.
    blush{0xfff0f3,0x3c2029}, deepBlush{0xffdde4,0x542b37},
    // The scroll bar and the strip of a scan.
    groove{0xe8eef6,0x222a37}, thumb{0x9fb1ca,0x4d5c74}, deepThumb{0x6585ad,0x7590b8}, track{0xd3def3,0x2b3a55},
    // Sectors: what is not on the map, its stripes and its name, and small entries together.
    blank{0xecf0f5,0x252d3a}, stripes{0xc9d3e0,0x3b475a}, blankName{0x44546c,0xa9b6c9}, crumbs{0xcfd9e7,0x3d4a5f};
constexpr int white=0xffffff;
}
