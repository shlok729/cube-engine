// wasm_api.cpp - extern "C" Emscripten bridge. Each call returns a pointer to a static buffer
// (safe: the module runs single-threaded inside a Web Worker; the caller must copy before the next call).
#include <cstdio>
#include <string>

#include "search.hpp"
#include "validator.hpp"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE
#endif

namespace {

bool g_ready = false;
double g_initMs = 0.0;
std::string g_out;

void ensureInit() {
    if (!g_ready) {
        g_initMs = cube::initEngine();
        g_ready = true;
    }
}

const char* ret(std::string s) {
    g_out = std::move(s);
    return g_out.c_str();
}

}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE const char* init_tables() {
    ensureInit();
    char buf[64];
    std::snprintf(buf, sizeof buf, "{\"ok\":true,\"initMs\":%.3f}", g_initMs);
    return ret(buf);
}

EMSCRIPTEN_KEEPALIVE const char* validate_cube(const char* facelets) {
    ensureInit();
    if (!facelets) return ret("{\"ok\":false,\"error\":\"No facelet string provided.\"}");
    return ret(cube::validateFacelets(facelets).toJson());
}

EMSCRIPTEN_KEEPALIVE const char* solve_cube(const char* facelets, int budget_ms) {
    ensureInit();
    if (!facelets) return ret("{\"ok\":false,\"error\":\"No facelet string provided.\"}");
    return ret(cube::solveFacelets(facelets, budget_ms < 0 ? 0 : budget_ms).toJson());
}

}  // extern "C"
