#pragma once
#include <cstdio>
#include <string>
inline int& failures() { static int f = 0; return f; }
inline int& checks()   { static int c = 0; return c; }
inline void check (bool ok, const std::string& what)
{
    ++checks();
    if (! ok) ++failures();
    std::printf ("%s %s\n", ok ? "  ok  " : " FEHL ", what.c_str());
}
inline std::string num (double v, int digits = 2) { char b[64]; std::snprintf (b, sizeof b, "%.*f", digits, v); return b; }
#define TEST_MAIN(name, body) int main() { std::printf ("== %s\n", name); body(); \
    std::printf ("== %d Pruefungen, %d Fehler\n", checks(), failures()); return failures() ? 1 : 0; }
