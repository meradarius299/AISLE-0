#pragma once

namespace gps {
// Input can produce several pointer events before the next audio update.
enum class InterfaceSound { None, Navigate, Adjust, Accept, Back, Denied };
}
