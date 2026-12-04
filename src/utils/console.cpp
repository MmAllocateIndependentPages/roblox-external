// console output
#include "console.h"
#include <stdio.h>

// set text color (ansi escape sequence)
static void rgb(int r, int g, int b) { printf("\x1b[38;2;%d;%d;%dm", r, g, b); }
static void reset() { printf("\x1b[0m"); }

// enable ansi escape codes on windows
void Con::Init() {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    GetConsoleMode(h, &mode);
    SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    SetConsoleTitleA("roblox-external");
}

// print banner
void Con::Banner() {
    printf("\n");
}

void Con::Info(const char* msg) {
    rgb(140, 100, 255); printf("  > "); reset();
    printf("%s\n", msg);
}

void Con::Warn(const char* msg) {
    rgb(255, 100, 100); printf("  x "); reset();
    printf("%s\n", msg);
}

void Con::Ok(const char* msg) {
    rgb(100, 255, 100); printf("  + "); reset();
    printf("%s\n", msg);
}
