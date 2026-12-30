#pragma once
#include "chart.hpp"
#include <chrono>
#include <cstdlib>

namespace demo {
// Milliseconds of a clock that never goes back.
inline double stamp(){
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline void require(bool valid){if(!valid)std::abort();}
}
