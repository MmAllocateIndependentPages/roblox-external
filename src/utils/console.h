// console output (ansi colored logging)
#pragma once
#include <windows.h>

namespace Con {
    void Init();              // enable ansi colors
    void Banner();            // print title
    void Info(const char* msg); // info message
    void Warn(const char* msg); // warning message
    void Ok(const char* msg);   // success message
}
