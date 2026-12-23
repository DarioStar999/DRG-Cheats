#pragma once
// Sottile strato su Direct2D/DirectWrite: pannelli di vetro, testo, icone vettoriali, liquido.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>

#include <map>
#include <string>
#include <vector>

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    float r() const { return x + w; }
    float b() const { return y + h; }
    bool has(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
    Rect inset(float d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; }
};

struct Color {
    float r = 1, g = 1, b = 1, a = 1;
    static Color hex(unsigned v, float a = 1) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f, a}; }
    Color alpha(float k) const { return {r, g, b, a * k}; }
    static Color mix(Color a, Color b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t}; }
};

enum class Align { Left, Center, Right };

std::wstring widen(const std::string& s);
std::string narrow(const std::wstring& s);

template <class T> struct Com {
    T* p = nullptr;
    Com() = default;
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
    ~Com() { reset(); }
    void reset() { if (p) p->Release(); p = nullptr; }
    T* operator->() const { return p; }
    T** put() { reset(); return &p; }
    explicit operator bool() const { return p != nullptr; }
};

class Canvas {
public:
    bool init(HWND w);
    void resize(int pw, int ph);
    void setDpi(float dpi);
    bool begin();
    void end();

    void clear(Color c);
    void fill(Rect r, float rad, Color c);
    void fillV(Rect r, float rad, Color top, Color bottom);
    void stroke(Rect r, float rad, Color c, float width = 1);
    void strokeV(Rect r, float rad, Color top, Color bottom, float width = 1);
    void glow(float cx, float cy, float rx, float ry, Color c);  // macchia radiale sfumata
    void circle(float cx, float cy, float r, Color c);
    void line(float x1, float y1, float x2, float y2, Color c, float width = 1);
    void text(const std::string& s, Rect r, float size, Color c, int weight = 400, Align a = Align::Left, bool wrap = false, bool middle = true);
    float measure(const std::string& s, float size, int weight = 400);
    void icon(const char* path, Rect r, Color c, float width = 1.6f);  // griglia 24x24
    void liquid(Rect r, float rad, float level, float phase, float amp, Color top, Color bottom);
    void glass(Rect r, float rad, float strength = 1);  // pannello di vetro con bordo speculare
    void pushClip(Rect r);
    void popClip();

private:
    ID2D1SolidColorBrush* solid(Color c);
    IDWriteTextFormat* format(float size, int weight);
    ID2D1PathGeometry* iconGeometry(const char* path);
    void vertical(Rect r, Color a, Color b, Com<ID2D1LinearGradientBrush>& out);

    HWND hwnd_ = nullptr;
    float dpi_ = 96;
    Com<ID2D1Factory> d2d_;
    Com<IDWriteFactory> dw_;
    Com<ID2D1HwndRenderTarget> rt_;
    Com<ID2D1SolidColorBrush> brush_;
    Com<ID2D1StrokeStyle> round_;
    std::map<std::pair<int, int>, IDWriteTextFormat*> formats_;
    std::map<const char*, ID2D1PathGeometry*> icons_;
    std::wstring family_;
};
