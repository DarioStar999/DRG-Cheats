#include "canvas.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

std::wstring widen(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(n, 0);
    if (n) MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], n);
    return w;
}
std::string narrow(const std::wstring& s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr);
    std::string o(n, 0);
    if (n) WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), &o[0], n, nullptr, nullptr);
    return o;
}

static D2D1_RECT_F rf(Rect r) { return D2D1::RectF(r.x, r.y, r.r(), r.b()); }
static D2D1_COLOR_F cf(Color c) { return D2D1::ColorF(c.r, c.g, c.b, c.a); }

// Wine/Proton non premoltiplica l'alfa delle sfumature come fa Windows: lo facciamo noi, solo li'.
static D2D1_COLOR_F gradientColor(Color c) {
    static const bool wine = GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version") != nullptr;
    return wine ? cf({c.r * c.a, c.g * c.a, c.b * c.a, c.a}) : cf(c);
}

bool Canvas::init(HWND w) {
    hwnd_ = w;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d_.put()))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dw_.put())))) return false;
    Com<IDWriteFontCollection> fonts;
    family_ = L"Segoe UI";
    if (SUCCEEDED(dw_->GetSystemFontCollection(fonts.put())))
        for (const wchar_t* f : {L"Segoe UI Variable Text", L"Segoe UI"}) {
            UINT32 i; BOOL ok = FALSE;
            if (SUCCEEDED(fonts->FindFamilyName(f, &i, &ok)) && ok) { family_ = f; break; }
        }
    d2d_->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND), nullptr, 0, round_.put());
    return true;
}

bool Canvas::begin() {
    if (!rt_) {
        RECT rc;
        GetClientRect(hwnd_, &rc);
        // alfa premoltiplicato: dove non dipingiamo si vede lo sfocato di DWM
        auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), dpi_, dpi_);
        auto wnd = D2D1::HwndRenderTargetProperties(hwnd_, D2D1::SizeU(rc.right, rc.bottom));
        if (FAILED(d2d_->CreateHwndRenderTarget(props, wnd, rt_.put()))) return false;
        rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        if (FAILED(rt_->CreateSolidColorBrush(D2D1::ColorF(1.f, 1.f, 1.f, 1.f), brush_.put()))) { rt_.reset(); return false; }
    }
    rt_->BeginDraw();
    return true;
}

void Canvas::end() {
    if (rt_->EndDraw() == HRESULT(D2DERR_RECREATE_TARGET)) { brush_.reset(); rt_.reset(); }
}

void Canvas::resize(int w, int h) { if (rt_) rt_->Resize(D2D1::SizeU(w, h)); }
void Canvas::setDpi(float dpi) { dpi_ = dpi; if (rt_) rt_->SetDpi(dpi, dpi); }
void Canvas::clear(Color c) { rt_->Clear(cf({c.r * c.a, c.g * c.a, c.b * c.a, c.a})); }

ID2D1SolidColorBrush* Canvas::solid(Color c) { brush_->SetColor(cf(c)); return brush_.p; }

void Canvas::vertical(Rect r, Color a, Color b, Com<ID2D1LinearGradientBrush>& out) {
    D2D1_GRADIENT_STOP st[2] = {{0, gradientColor(a)}, {1, gradientColor(b)}};
    Com<ID2D1GradientStopCollection> sc;
    if (SUCCEEDED(rt_->CreateGradientStopCollection(st, 2, sc.put())))
        rt_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(r.x, r.y), D2D1::Point2F(r.x, r.b())), sc.p, out.put());
}

void Canvas::fill(Rect r, float rad, Color c) { rt_->FillRoundedRectangle(D2D1::RoundedRect(rf(r), rad, rad), solid(c)); }
void Canvas::stroke(Rect r, float rad, Color c, float w) { rt_->DrawRoundedRectangle(D2D1::RoundedRect(rf(r.inset(w / 2)), rad, rad), solid(c), w); }
void Canvas::fillV(Rect r, float rad, Color a, Color b) {
    Com<ID2D1LinearGradientBrush> g;
    vertical(r, a, b, g);
    if (g) rt_->FillRoundedRectangle(D2D1::RoundedRect(rf(r), rad, rad), g.p);
}
void Canvas::strokeV(Rect r, float rad, Color a, Color b, float w) {
    Com<ID2D1LinearGradientBrush> g;
    vertical(r, a, b, g);
    if (g) rt_->DrawRoundedRectangle(D2D1::RoundedRect(rf(r.inset(w / 2)), rad, rad), g.p, w);
}

void Canvas::glow(float cx, float cy, float rx, float ry, Color c) {
    D2D1_GRADIENT_STOP st[3] = {{0, gradientColor(c)}, {0.45f, gradientColor(c.alpha(0.42f))}, {1, gradientColor(c.alpha(0))}};
    Com<ID2D1GradientStopCollection> sc;
    Com<ID2D1RadialGradientBrush> g;
    if (FAILED(rt_->CreateGradientStopCollection(st, 3, sc.put()))) return;
    if (FAILED(rt_->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(cx, cy), D2D1::Point2F(0, 0), rx, ry), sc.p, g.put()))) return;
    rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rx, ry), g.p);
}

void Canvas::circle(float x, float y, float r, Color c) { rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), r, r), solid(c)); }
void Canvas::line(float a, float b, float c, float d, Color k, float w) { rt_->DrawLine(D2D1::Point2F(a, b), D2D1::Point2F(c, d), solid(k), w, round_.p); }

IDWriteTextFormat* Canvas::format(float size, int weight) {
    auto& f = formats_[{int(size * 10), weight}];
    if (!f) dw_->CreateTextFormat(family_.c_str(), nullptr, DWRITE_FONT_WEIGHT(weight), DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"", &f);
    return f;
}

void Canvas::text(const std::string& s, Rect r, float size, Color c, int weight, Align a, bool wrap, bool middle) {
    IDWriteTextFormat* f = format(size, weight);
    if (!f || s.empty() || r.w <= 0) return;
    std::wstring w = widen(s);
    Com<IDWriteTextLayout> l;
    if (FAILED(dw_->CreateTextLayout(w.c_str(), UINT32(w.size()), f, r.w, r.h, l.put()))) return;
    l->SetTextAlignment(a == Align::Center ? DWRITE_TEXT_ALIGNMENT_CENTER : a == Align::Right ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
    l->SetParagraphAlignment(middle ? DWRITE_PARAGRAPH_ALIGNMENT_CENTER : DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    l->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    if (!wrap) {
        DWRITE_TRIMMING t{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        Com<IDWriteInlineObject> dots;
        if (SUCCEEDED(dw_->CreateEllipsisTrimmingSign(f, dots.put()))) l->SetTrimming(&t, dots.p);
    }
    rt_->DrawTextLayout(D2D1::Point2F(r.x, r.y), l.p, solid(c), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

float Canvas::measure(const std::string& s, float size, int weight) {
    IDWriteTextFormat* f = format(size, weight);
    std::wstring w = widen(s);
    Com<IDWriteTextLayout> l;
    if (!f || FAILED(dw_->CreateTextLayout(w.c_str(), UINT32(w.size()), f, 4000, 100, l.put()))) return 0;
    l->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    DWRITE_TEXT_METRICS m{};
    l->GetMetrics(&m);
    return m.widthIncludingTrailingWhitespace;
}

// Comandi: M x y | L x y ... | C x1 y1 x2 y2 x y | O cx cy r | Z
ID2D1PathGeometry* Canvas::iconGeometry(const char* path) {
    auto& g = icons_[path];
    if (g || FAILED(d2d_->CreatePathGeometry(&g))) return g;
    Com<ID2D1GeometrySink> s;
    g->Open(s.put());
    bool open = false;
    auto close = [&](D2D1_FIGURE_END e) { if (open) s->EndFigure(e); open = false; };
    char cmd = 0;
    for (const char* p = path; *p;) {
        if (*p == ' ') { p++; continue; }
        if ((*p >= 'A' && *p <= 'Z')) {
            cmd = *p++;
            if (cmd == 'Z') close(D2D1_FIGURE_END_CLOSED);
            continue;
        }
        float v[6];
        int n = cmd == 'C' ? 6 : cmd == 'O' ? 3 : 2;
        for (int i = 0; i < n; i++) { char* e; v[i] = strtof(p, &e); p = e; while (*p == ' ') p++; }
        if (cmd == 'M') {
            close(D2D1_FIGURE_END_OPEN);
            s->BeginFigure(D2D1::Point2F(v[0], v[1]), D2D1_FIGURE_BEGIN_HOLLOW);
            open = true;
            cmd = 'L';
        } else if (cmd == 'L') {
            s->AddLine(D2D1::Point2F(v[0], v[1]));
        } else if (cmd == 'C') {
            s->AddBezier(D2D1::BezierSegment(D2D1::Point2F(v[0], v[1]), D2D1::Point2F(v[2], v[3]), D2D1::Point2F(v[4], v[5])));
        } else {
            close(D2D1_FIGURE_END_OPEN);
            float k = v[2] * 0.5523f, x = v[0], y = v[1], r = v[2];
            s->BeginFigure(D2D1::Point2F(x + r, y), D2D1_FIGURE_BEGIN_HOLLOW);
            s->AddBezier(D2D1::BezierSegment(D2D1::Point2F(x + r, y + k), D2D1::Point2F(x + k, y + r), D2D1::Point2F(x, y + r)));
            s->AddBezier(D2D1::BezierSegment(D2D1::Point2F(x - k, y + r), D2D1::Point2F(x - r, y + k), D2D1::Point2F(x - r, y)));
            s->AddBezier(D2D1::BezierSegment(D2D1::Point2F(x - r, y - k), D2D1::Point2F(x - k, y - r), D2D1::Point2F(x, y - r)));
            s->AddBezier(D2D1::BezierSegment(D2D1::Point2F(x + k, y - r), D2D1::Point2F(x + r, y - k), D2D1::Point2F(x + r, y)));
            s->EndFigure(D2D1_FIGURE_END_CLOSED);
        }
    }
    close(D2D1_FIGURE_END_OPEN);
    s->Close();
    return g;
}

void Canvas::icon(const char* path, Rect r, Color c, float width) {
    ID2D1PathGeometry* g = iconGeometry(path);
    if (!g) return;
    float k = r.w / 24;
    D2D1_MATRIX_3X2_F old;
    rt_->GetTransform(&old);
    rt_->SetTransform(D2D1::Matrix3x2F(k, 0, 0, k, r.x, r.y) * *D2D1::Matrix3x2F::ReinterpretBaseType(&old));
    rt_->DrawGeometry(g, solid(c), width / k, round_.p);
    rt_->SetTransform(old);
}

void Canvas::liquid(Rect r, float rad, float level, float phase, float amp, Color a, Color b) {
    if (level <= 0.001f) return;
    level = std::min(level, 1.f);
    float y0 = r.b() - r.h * level;
    if (level > 0.97f) amp *= 0.3f;
    // quanto rientra il bordo arrotondato alla distanza d dal lato
    auto inset = [&](float d) { return d >= rad ? 0.f : rad - std::sqrt(std::max(0.f, rad * rad - (rad - d) * (rad - d))); };
    constexpr int N = 48;
    for (int layer = 0; layer < 2; layer++) {
        Com<ID2D1PathGeometry> g;
        Com<ID2D1GeometrySink> s;
        if (FAILED(d2d_->CreatePathGeometry(g.put())) || FAILED(g->Open(s.put()))) return;
        for (int i = 0; i <= N; i++) {
            float t = float(i) / N, x = r.w * t, in = inset(std::min(x, r.w - x));
            float w = std::sin(t * 7.f + phase + layer * 1.9f) * amp + std::sin(t * 13.f - phase * 1.4f) * amp * 0.35f;
            auto p = D2D1::Point2F(r.x + x, std::clamp(y0 + w - (layer ? 0 : amp * 0.8f), r.y + in, r.b() - in));
            if (i) s->AddLine(p); else s->BeginFigure(p, D2D1_FIGURE_BEGIN_FILLED);
        }
        for (int i = N; i >= 0; i--) {
            float x = r.w * i / N;
            s->AddLine(D2D1::Point2F(r.x + x, r.b() - inset(std::min(x, r.w - x))));
        }
        s->EndFigure(D2D1_FIGURE_END_CLOSED);
        s->Close();
        Com<ID2D1LinearGradientBrush> br;
        float k = layer ? 1.f : 0.4f;
        vertical({r.x, y0 - amp, r.w, r.b() - y0 + amp}, a.alpha(k), b.alpha(k), br);
        if (br) rt_->FillGeometry(g.p, br.p);
    }
}

void Canvas::glass(Rect r, float rad, float k) {
    fillV(r, rad, {1, 1, 1, 0.105f * k}, {1, 1, 1, 0.035f * k});
    strokeV(r, rad, {1, 1, 1, 0.30f * k}, {1, 1, 1, 0.06f * k});
}

void Canvas::pushClip(Rect r) { rt_->PushAxisAlignedClip(rf(r), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); }
void Canvas::popClip() { rt_->PopAxisAlignedClip(); }
