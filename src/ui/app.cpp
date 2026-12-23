#include "app.h"

#include <algorithm>
#include <cmath>
#include <fstream>

namespace {
const Color kText = Color::hex(0xF6F1F7), kMuted = Color::hex(0xF6F1F7, 0.62f), kFaint = Color::hex(0xF6F1F7, 0.40f);
const Color kRose = Color::hex(0xFF6B98), kRoseDeep = Color::hex(0xA81E5B), kIce = Color::hex(0x8EDCF2), kIceDeep = Color::hex(0x2A78B8);
const Color kGood = Color::hex(0x8FE3A8), kBad = Color::hex(0xFF7A7A);
const unsigned kAccents[] = {0xFFB65C, 0xFF7FA8, 0x7FD9F0, 0xB79CFF, 0x9BE38A};

const char* const kIcHome = "M 4 11 L 12 4 L 20 11 M 6 9.5 L 6 20 L 18 20 L 18 9.5 M 10 20 L 10 14 L 14 14 L 14 20";
const char* const kIcGear = "O 12 12 3 M 12 3 L 12 6 M 12 18 L 12 21 M 3 12 L 6 12 M 18 12 L 21 12 M 5.6 5.6 L 7.8 7.8 M 16.2 16.2 L 18.4 18.4 M 5.6 18.4 L 7.8 16.2 M 16.2 7.8 L 18.4 5.6";
const char* const kIcSearch = "O 10.5 10.5 6 M 15 15 L 20 20";
const char* const kIcClose = "M 6 6 L 18 18 M 18 6 L 6 18";
const char* const kIcMin = "M 6 12 L 18 12";
const char* const kIcStop = "O 12 13 7.5 M 12 3 L 12 12";
const char* const kIcStar = "M 12 4 L 14.4 9.2 L 20 9.9 L 15.9 13.7 L 17 19.3 L 12 16.5 L 7 19.3 L 8.1 13.7 L 4 9.9 L 9.6 9.2 Z";
const char* const kIcCheck = "M 5.5 12.5 L 10 17 L 18.5 7.5";
const char* const kIcKey = "M 4 7 L 20 7 L 20 17 L 4 17 Z M 8 13.5 L 16 13.5 M 7.5 10 L 7.6 10 M 12 10 L 12.1 10 M 16.4 10 L 16.5 10";
const char* const kIcLogo = "M 5 4 L 19 4 L 16.5 20 L 7.5 20 Z M 6.1 11 C 8.5 9.5 10.5 12.5 12.5 11.2 C 14.5 10 16 11 17.9 11";
const char* const kIcMinus = "M 7 12 L 17 12";
const char* const kIcPlus = "M 7 12 L 17 12 M 12 7 L 12 17";
struct CatInfo { const char *it, *en, *itD, *enD, *icon; };
const CatInfo kCats[] = {
    {"Femme", "Femme", "Il suo alcol, il suo limite, il suo bust", "Her alcohol, her limit, her bust", "M 5 4 L 19 4 L 12 13 Z M 12 13 L 12 20 M 8 20 L 16 20"},
    {"Giocatore", "Player", "Resta in piedi, qualunque cosa ti versino", "Stay on your feet, whatever they pour", "O 12 8 4 M 4.5 20 C 5 15.5 8 14 12 14 C 16 14 19 15.5 19.5 20"},
    {"Progressione", "Progression", "Monete, livelli, round e trick", "Coins, levels, rounds and tricks", "M 4 20 L 4 14 M 9.3 20 L 9.3 10 M 14.6 20 L 14.6 13 M 20 20 L 20 5"},
    {"Sfida", "Match", "Turni, gauge, moltiplicatori e mazzo", "Turns, gauge, multipliers and deck", "M 13 3 L 6 13.5 L 11.5 13.5 L 11 21 L 18 10.5 L 12.5 10.5 Z"},
    {"Bicchieri", "Glasses", "Cosa c'è dentro, e quanto è forte", "What's inside, and how strong it is", "M 2.5 12 C 6 6.5 9 5.5 12 5.5 C 15 5.5 18 6.5 21.5 12 C 18 17.5 15 18.5 12 18.5 C 9 18.5 6 17.5 2.5 12 Z O 12 12 3"},
    {"Regole", "Rules", "I numeri su cui si regge la partita", "The numbers the game is built on", "M 12 4 L 12 20 M 8 20 L 16 20 M 4.5 7 L 19.5 7 M 5.5 7 L 3 13.5 L 8 13.5 Z M 18.5 7 L 16 13.5 L 21 13.5 Z"},
    {"Esplorazione", "Exploration", "Ricerche, conigli, anime e oggetti", "Searches, rabbits, souls and items", "O 12 12 8.5 M 15.5 8.5 L 13.5 13.5 L 8.5 15.5 L 10.5 10.5 Z"},
    {"Mondo e dati", "World and save", "Tempo, visuale, effetti e snapshot", "Time, view, effects and snapshots", "O 12 12 8.5 M 12 7 L 12 12 L 15.5 14"},
    {"Trick e mazzo", "Tricks and deck", "Costruisci la mano e il mazzo che vuoi", "Build the hand and the deck you want", "M 4 7 L 12 4.5 L 16 17 L 8 19.5 Z M 14.5 5 L 20 5 L 20 18.5 L 17.5 18.5"},
    {"Divertimento", "Fun", "Esperimenti inutili e bellissimi", "Useless, beautiful experiments", "O 12 12 8.5 M 8 14 C 9.5 17 14.5 17 16 14 M 9 9 L 9 10 M 15 9 L 15 10"},
    {"Sfide estreme", "Hard mode", "Funzioni contro di te, per chi vince troppo", "Features against you, for those who win too much", "M 12 3 C 13 7 18 9 18 14.5 C 18 18 15.5 20.5 12 20.5 C 8.5 20.5 6 18 6 14.5 C 6 12 7.5 10.5 8.5 9 C 9 11 10 11.5 10.5 11.5 C 11.5 9 11 6 12 3 Z"},
    {"Stile", "Style", "Colori, telecamera, musica e dialoghi", "Colours, camera, music and dialogue", "M 4 8 L 20 8 L 20 19 L 4 19 Z M 8 8 L 9.5 5 L 14.5 5 L 16 8 O 12 13.5 3"},
    {"Combo", "Combos", "Un tocco, più funzioni insieme", "One tap, several features at once", "M 12 3.5 L 20.5 8 L 12 12.5 L 3.5 8 Z M 3.5 12 L 12 16.5 L 20.5 12 M 3.5 16 L 12 20.5 L 20.5 16"},
};

std::string lower(std::string s) { for (auto& c : s) c = char(tolower((unsigned char)c)); return s; }
u64 hashOf(int a, int b) { return u64(u32(a)) << 32 | u32(b); }
bool isToggle(Kind k) { return k == Kind::Toggle || k == Kind::ToggleValue; }

std::string grouped(int v) {
    std::string s = std::to_string(std::abs(v));
    for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(i, "\xE2\x80\xAF");
    return (v < 0 ? "-" : "") + s;
}
}  // namespace

// ------------------------------------------------------------------ impostazioni

void Settings::load() {
    italian = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ITALIAN;
    keys = {{"femme.max", VK_F1}, {"femme.brink", VK_F2}, {"femme.zero", VK_F3}, {"player.zero", VK_F4}, {"femme.freeze", VK_F5}, {"player.god", VK_F6}, {"glass.peek", VK_F7}, {"coins.add1000", VK_F8}};
    favs = {"player.god", "glass.peek", "coins.lock", "femme.alwaysbrink"};
    std::ifstream f((dataDir() + L"\\settings.ini").c_str());
    if (!f) return;
    keys.clear();
    favs.clear();
    for (std::string l; std::getline(f, l);) {
        size_t e = l.find('=');
        if (e == std::string::npos) continue;
        std::string k = l.substr(0, e), v = l.substr(e + 1);
        if (k == "italian") italian = v == "1";
        else if (k == "topmost") topmost = v == "1";
        else if (k == "accent") accent = std::clamp(atoi(v.c_str()), 0, int(std::size(kAccents)) - 1);
        else if (k == "tint") tint = std::clamp(float(atof(v.c_str())), 0.2f, 1.f);
        else if (k == "menukey") menuKey = atoi(v.c_str());
        else if (k.rfind("key.", 0) == 0) keys[k.substr(4)] = atoi(v.c_str());
        else if (k.rfind("val.", 0) == 0) vals[k.substr(4)] = atof(v.c_str());
        else if (k.rfind("fav.", 0) == 0) favs.insert(k.substr(4));
    }
}

void Settings::save() const {
    std::ofstream f((dataDir() + L"\\settings.ini").c_str(), std::ios::trunc);
    f << "italian=" << italian << "\ntopmost=" << topmost << "\naccent=" << accent << "\ntint=" << tint << "\nmenukey=" << menuKey << "\n";
    for (auto& [k, v] : keys) f << "key." << k << "=" << v << "\n";
    for (auto& [k, v] : vals) f << "val." << k << "=" << v << "\n";
    for (auto& k : favs) f << "fav." << k << "=1\n";
}

std::string keyName(int vk) {
    if (vk >= VK_F1 && vk <= VK_F24) return "F" + std::to_string(vk - VK_F1 + 1);
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) return std::string(1, char(vk));
    if (vk == VK_INSERT) return "Ins";
    wchar_t b[40] = L"";
    UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    if (vk == VK_DELETE || vk == VK_HOME || vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT || (vk >= VK_LEFT && vk <= VK_DOWN)) sc |= 0x100;
    return GetKeyNameTextW(LONG(sc << 16), b, 40) ? narrow(b) : "#" + std::to_string(vk);
}

void App::reloadValues() {
    for (size_t i = 0; i < val_.size(); i++) {
        auto& f = e_.features()[i];
        auto it = s_.vals.find(f.id);
        val_[i] = it == s_.vals.end() ? f.def : std::clamp(it->second, f.min, f.max);
    }
}

Color App::accent() const { return Color::hex(kAccents[s_.accent]); }

// ------------------------------------------------------------------ mattoni

float App::anim(u64 id, float target, float speed) {
    auto it = an_.emplace(id, target).first;
    it->second += (target - it->second) * std::min(1.f, dt_ * speed);
    return it->second;
}

bool App::button(Rect r, const std::string& label, bool primary, const char* icon, bool enabled) {
    bool h = enabled && hot(r), d = h && in_->down;
    float k = enabled ? 1.f : 0.35f, rad = r.h / 2;
    if (primary) {
        Color a = accent();
        c_.fillV(r, rad, a.alpha((h ? 1.f : 0.88f) * k), Color::mix(a, {0, 0, 0, 1}, d ? 0.35f : 0.18f).alpha(k));
        c_.strokeV(r, rad, {1, 1, 1, 0.55f * k}, {1, 1, 1, 0.08f * k});
    } else {
        c_.fillV(r, rad, {1, 1, 1, (d ? 0.10f : h ? 0.24f : 0.15f) * k}, {1, 1, 1, (h ? 0.12f : 0.06f) * k});
        c_.strokeV(r, rad, {1, 1, 1, 0.38f * k}, {1, 1, 1, 0.08f * k});
    }
    Color t = primary ? Color::hex(0x1C0E18, k) : kText.alpha(k);
    float tw = label.empty() ? 0 : c_.measure(label, 12.5f, 600), iw = icon ? 16.f : 0, gap = icon && tw > 0 ? 6.f : 0;
    float x = r.x + (r.w - tw - iw - gap) / 2;
    if (icon) c_.icon(icon, {x, r.y + r.h / 2 - 8, 16, 16}, t);
    if (tw > 0) c_.text(label, {x + iw + gap, r.y, tw + 4, r.h}, 12.5f, t, 600);
    return enabled && click(r);
}

bool App::iconButton(Rect r, const char* icon, Color c, float s) {
    bool h = hot(r);
    if (h) c_.fill(r, 8, {1, 1, 1, in_->down ? 0.08f : 0.14f});
    c_.icon(icon, {r.x + (r.w - s) / 2, r.y + (r.h - s) / 2, s, s}, h ? Color{c.r, c.g, c.b, 1} : c);
    return click(r);
}

bool App::toggleSwitch(Rect r, bool on, u64 id, bool enabled) {
    float t = anim(id, on ? 1.f : 0.f, 16), k = enabled ? 1.f : 0.35f;
    Color a = accent();
    c_.fill(r, r.h / 2, Color::mix({0, 0, 0, 0.28f}, a.alpha(0.92f), t).alpha(k));
    c_.strokeV(r, r.h / 2, {1, 1, 1, (0.16f + 0.35f * t) * k}, {1, 1, 1, 0.22f * k});
    float rad = r.h / 2 - 3, cx = r.x + r.h / 2 + (r.w - r.h) * t;
    c_.circle(cx, r.y + r.h / 2 + 1, rad, {0, 0, 0, 0.22f * k});
    c_.circle(cx, r.y + r.h / 2, rad, {1, 1, 1, (0.85f + 0.15f * t) * k});
    return enabled && click({r.x - 6, r.y - 6, r.w + 12, r.h + 12});
}

void App::startEdit(int id, const std::string& t) {
    if (edit_ != -1) commitEdit(true);
    edit_ = id; buf_ = t; selectAll_ = true; capture_ = -1;
}

void App::commitEdit(bool apply) {
    if (edit_ >= 0 && apply && !buf_.empty()) {
        auto& f = e_.features()[edit_];
        std::string b = buf_;
        std::replace(b.begin(), b.end(), ',', '.');
        val_[edit_] = std::clamp(atof(b.c_str()), f.min, f.max);
        s_.vals[f.id] = val_[edit_];
        s_.save();
        if (f.kind == Kind::ToggleValue && st_.f.size() > size_t(edit_) && st_.f[edit_].on) e_.setToggle(edit_, true, val_[edit_]);
    }
    edit_ = -1;
}

// Casella di testo. Restituisce true quando si preme Invio.
bool App::field(Rect r, int id, std::string shown, Align a) {
    bool on = edit_ == id, enter = false;
    if (on) {
        for (wchar_t ch : in_->chars) {
            if (ch == 8) {
                if (selectAll_) buf_.clear();
                else while (!buf_.empty()) { unsigned char l = buf_.back(); buf_.pop_back(); if ((l & 0xC0) != 0x80) break; }
                selectAll_ = false;
            } else if (ch >= 32 && (id == kSearchEdit || (ch < 128 && strchr("0123456789.,-", char(ch))))) {
                if (selectAll_) buf_.clear();
                selectAll_ = false;
                if (buf_.size() < 40) buf_ += narrow(std::wstring(1, ch));
            }
        }
        in_->chars.clear();
        shown = buf_;
        enter = in_->key == VK_RETURN;
    }
    c_.fill(r, 9, {0, 0, 0, on ? 0.34f : 0.22f});
    if (on) c_.stroke(r, 9, accent().alpha(0.9f), 1.4f);
    else c_.strokeV(r, 9, {1, 1, 1, 0.08f}, {1, 1, 1, hot(r) ? 0.34f : 0.20f});
    Rect t = {r.x + 10, r.y, r.w - 20, r.h};
    float w = std::min(c_.measure(shown, 13, 600), t.w);
    float x = a == Align::Center ? t.x + (t.w - w) / 2 : t.x;
    if (on && selectAll_ && !shown.empty()) c_.fill({x - 2, r.y + 6, w + 4, r.h - 12}, 4, accent().alpha(0.35f));
    c_.text(shown, t, 13, kText, 600, a);
    if (on && std::fmod(time_, 1.f) < 0.55f) c_.line(x + w + 1.5f, r.y + 8, x + w + 1.5f, r.b() - 8, kText, 1.2f);
    return enter;
}

std::string App::fmt(double v, double step) const {
    if (step >= 1 && std::floor(v) == v) return std::to_string((long long)v);
    char b[32];
    snprintf(b, sizeof b, "%.2f", v);
    std::string s = b;
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
    return s;
}

void App::activate(int i) {
    auto& f = e_.features()[i];
    if (isToggle(f.kind)) e_.setToggle(i, !(size_t(i) < st_.f.size() && st_.f[i].on), val_[i]);
    else e_.trigger(i, val_[i]);
}

void App::fire(int i) { activate(i); }

void App::toast(const std::string& t, bool err) {
    if (!toasts_.empty() && toasts_.back().t == t) { toasts_.back().age = std::min(toasts_.back().age, 0.3f); return; }
    toasts_.push_back({t, err, 0});
    if (toasts_.size() > 4) toasts_.erase(toasts_.begin());
}

void App::scrollArea(Rect r, float content) {
    float mx = std::max(0.f, content - r.h);
    if (r.has(in_->x, in_->y)) target_ -= in_->wheel * 90;
    target_ = std::clamp(target_, 0.f, mx);
    scroll_ += (target_ - scroll_) * std::min(1.f, dt_ * 18);
    scroll_ = std::clamp(scroll_, 0.f, mx);
    if (mx > 0) {
        float h = std::max(36.f, r.h * r.h / content), y = r.y + (r.h - h) * (scroll_ / mx);
        c_.fill({r.r() - 5, y, 4, h}, 2, {1, 1, 1, 0.24f});
    }
}

// ------------------------------------------------------------------ frame

void App::frame(float w, float h, Input& in, bool backdrop) {
    ULONGLONG now = GetTickCount64();
    dt_ = last_ ? std::clamp((now - last_) / 1000.f, 0.001f, 0.05f) : 0.016f;
    last_ = now;
    time_ += dt_;
    in_ = &in;
    W_ = w; H_ = h;
    st_ = e_.snapshot();
    u64 n;
    auto logs = e_.logs(&n);
    for (size_t i = logs.size() - std::min<size_t>(size_t(n - logSeen_), logs.size()); i < logs.size(); i++)
        if (logs[i].text.rfind("GUObject", 0) && logs[i].text.rfind("FName", 0) && logs[i].text.rfind("ProcessEvent  ", 0)) toast(logs[i].text, logs[i].error);
    logSeen_ = n;

    // cattura di un tasto per una hotkey
    if (capture_ != -1 && in.key) {
        auto id = e_.features()[capture_].id;
        if (in.key == VK_DELETE || in.key == VK_BACK) s_.keys.erase(id);
        else if (in.key == s_.menuKey) toast(L("Tasto già usato per mostrare il menu", "Key already used to show the menu"), true);
        else if (in.key != VK_ESCAPE) {
            for (auto it = s_.keys.begin(); it != s_.keys.end();) it = it->second == in.key ? s_.keys.erase(it) : std::next(it);
            s_.keys[id] = in.key;
        }
        capture_ = -1;
        in.key = 0;
        in.chars.clear();
        s_.save();
        if (onSettings) onSettings();
    }
    if (edit_ != -1 && in.key == VK_ESCAPE) { if (edit_ == kSearchEdit) buf_.clear(), search_.clear(); edit_ = -1; }
    int editBefore = edit_;

    // sfondo: con lo sfocato di DWM basta una tinta, altrimenti si dipinge tutto
    float tint = backdrop ? s_.tint : 1.f;
    c_.clear(Color::hex(0x170C1C, tint));
    float g = backdrop ? 0.55f + 0.45f * s_.tint : 1.f;
    c_.glow(w * 0.16f + std::sin(time_ * 0.21f) * 40, h * 0.10f, w * 0.52f, h * 0.68f, kRoseDeep.alpha(0.55f * g));
    c_.glow(w * 0.92f, h * 0.30f + std::cos(time_ * 0.17f) * 40, w * 0.46f, h * 0.70f, Color::hex(0x3A2C9C, 0.55f * g));
    c_.glow(w * 0.58f + std::cos(time_ * 0.13f) * 60, h * 1.05f, w * 0.55f, h * 0.55f, Color::mix(accent(), {0, 0, 0, 1}, 0.35f).alpha(0.42f * g));
    c_.strokeV({0, 0, w, h}, 10, {1, 1, 1, 0.42f}, {1, 1, 1, 0.10f});

    clip_ = {0, 0, w, h};
    noDrag_.clear();
    titlebar({0, 0, w, 60});
    sidebar({14, 62, 196, h - 76});
    Rect body{224, 62, w - 238, h - 76};
    if (edit_ == kSearchEdit) search_ = buf_;
    if (!search_.empty()) page(body);
    else if (page_ == kHome) home(body);
    else if (page_ == kSettings) settings(body);
    else page(body);
    clip_ = {0, 0, w, h};
    toasts(w, h);

    // un clic fuori dalla casella conferma il valore
    if (in.clicked && edit_ != -1 && edit_ == editBefore && edit_ != kSearchEdit) commitEdit(true);
    if (in.clicked && capture_ != -1 && in.x >= 0 && editBefore == -1 && !hot({224, 62, W_ - 238, H_ - 76})) capture_ = -1;
    if (in.key == VK_RETURN && edit_ == kSearchEdit) edit_ = -1;
}

bool App::isDrag(float x, float y) const {
    if (y >= 58) return false;
    for (auto& r : noDrag_) if (r.has(x, y)) return false;
    return true;
}

void App::titlebar(Rect r) {
    Color a = accent();
    c_.icon(kIcLogo, {24, 17, 26, 26}, a, 1.8f);
    c_.text("DGR Cheats", {58, 0, 140, r.h}, 17, kText, 700);

    Rect s{224, 14, 300, 32};
    noDrag_.push_back(s);
    bool on = edit_ == kSearchEdit;
    if (click(s) && !on) startEdit(kSearchEdit, search_);
    c_.fill(s, 16, {0, 0, 0, 0.22f});
    if (on) c_.stroke(s, 16, a.alpha(0.9f), 1.4f); else c_.strokeV(s, 16, {1, 1, 1, 0.10f}, {1, 1, 1, 0.24f});
    c_.icon(kIcSearch, {s.x + 11, s.y + 8, 16, 16}, kMuted);
    if (on) {
        for (wchar_t ch : in_->chars) {
            if (ch == 8) { if (selectAll_) buf_.clear(); else while (!buf_.empty()) { unsigned char l = buf_.back(); buf_.pop_back(); if ((l & 0xC0) != 0x80) break; } }
            else if (ch >= 32 && buf_.size() < 40) { if (selectAll_) buf_.clear(); buf_ += narrow(std::wstring(1, ch)); }
            selectAll_ = false;
            target_ = 0;
        }
        in_->chars.clear();
    }
    std::string q = on ? buf_ : search_;
    if (q.empty()) c_.text(L("Cerca tra ", "Search ") + std::to_string(e_.features().size()) + L(" funzioni", " features"), {s.x + 34, s.y, 230, s.h}, 13, kFaint);
    else c_.text(q, {s.x + 34, s.y, 226, s.h}, 13, kText, 600);
    if (on && std::fmod(time_, 1.f) < 0.55f) { float x = s.x + 35 + std::min(226.f, c_.measure(q, 13, 600)); c_.line(x, s.y + 9, x, s.b() - 9, kText, 1.2f); }
    if (!q.empty() && iconButton({s.r() - 30, s.y + 4, 24, 24}, kIcClose, kMuted, 13)) { search_.clear(); buf_.clear(); edit_ = -1; }

    float x = r.r() - 46;
    auto win = [&](const char* ic, Color c) { Rect b{x, 14, 32, 32}; noDrag_.push_back(b); x -= 34; return iconButton(b, ic, c, 16); };
    if (win(kIcClose, kMuted) && onClose) onClose();
    if (win(kIcMin, kMuted) && onMinimize) onMinimize();
    std::string pl = L("Spegni tutto", "All off");
    float pw = c_.measure(pl, 12.5f, 600) + 46;
    Rect p{x + 30 - pw, 14, pw, 32};
    noDrag_.push_back(p);
    int active = 0;
    for (auto& f : st_.f) active += f.on;
    if (button(p, pl, false, kIcStop, active > 0)) e_.panic();

    // stato del collegamento
    std::string t; Color dot = kFaint;
    switch (st_.status) {
        case Game::Status::NoGame: t = L("In attesa del gioco", "Waiting for the game"); break;
        case Game::Status::Resolving: t = L("Leggo gli offset", "Reading offsets"); dot = a; break;
        case Game::Status::Ready: t = L("Collegato", "Connected"); dot = kGood; break;
        case Game::Status::Unsupported: t = L("Caricamento o versione non leggibile", "Loading, or unreadable version"); dot = a; break;
        case Game::Status::Denied: t = L("Avvia come amministratore", "Run as administrator"); dot = kBad; break;
    }
    float tw = c_.measure(t, 12.5f, 600);
    float sx = p.x - 24 - tw;
    float pulse = st_.status == Game::Status::Ready ? 1.f : 0.5f + 0.5f * std::sin(time_ * 4);
    c_.glow(sx - 12, 30, 11, 11, dot.alpha(0.6f * pulse));
    c_.circle(sx - 12, 30, 3.6f, dot);
    c_.text(t, {sx, 14, tw + 6, 32}, 12.5f, kMuted, 600);
}

void App::sidebar(Rect r) {
    c_.glass(r, 16, 0.9f);
    float y = r.y + 8;
    const float sp = std::min(43.f, (r.h - 24) / (int(Cat::Count) + 2)), ih = sp - 3;  // tutte le voci ci stanno sempre
    auto item = [&](int id, const std::string& name, const char* icon, int badge) {
        Rect b{r.x + 8, y, r.w - 16, ih};
        bool sel = page_ == id && search_.empty();
        float t = anim(hashOf(1, id), sel ? 1.f : hot(b) ? 0.4f : 0.f);
        if (t > 0.01f) { c_.fillV(b, 11, {1, 1, 1, 0.20f * t}, {1, 1, 1, 0.08f * t}); c_.strokeV(b, 11, {1, 1, 1, 0.40f * t}, {1, 1, 1, 0.05f * t}); }
        c_.icon(icon, {b.x + 11, b.y + ih / 2 - 9, 18, 18}, sel ? accent() : kMuted, 1.6f);
        c_.text(name, {b.x + 39, b.y, b.w - 66, b.h}, 13, sel ? kText : kMuted, 600);
        if (badge) { c_.fill({b.r() - 28, b.y + ih / 2 - 9, 19, 18}, 9, accent().alpha(0.95f)); c_.text(std::to_string(badge), {b.r() - 28, b.y + ih / 2 - 9, 19, 18}, 11, Color::hex(0x1C0E18), 700, Align::Center); }
        if (click(b)) { page_ = id; scroll_ = target_ = 0; search_.clear(); buf_.clear(); if (edit_ != -1) commitEdit(true); }
        y += sp;
    };
    item(kHome, L("Panoramica", "Overview"), kIcHome, 0);
    for (int i = 0; i < int(Cat::Count); i++) {
        int n = 0;
        for (size_t k = 0; k < st_.f.size(); k++) n += st_.f[k].on && int(e_.features()[k].cat) == i;
        item(i, L(kCats[i].it, kCats[i].en), kCats[i].icon, n);
    }
    y = r.b() - sp - 5;
    item(kSettings, L("Impostazioni", "Settings"), kIcGear, 0);
}

// ------------------------------------------------------------------ schede delle funzioni

void App::card(int i, Rect r) {
    if (r.b() < clip_.y || r.y > clip_.b()) return;
    auto& f = e_.features()[i];
    Snapshot::F s = size_t(i) < st_.f.size() ? st_.f[i] : Snapshot::F{};
    bool ready = st_.status == Game::Status::Ready, usable = ready && s.available, h = hot(r);
    float on = anim(hashOf(2, i), s.on ? 1.f : 0.f);
    Color a = accent();
    c_.glass(r, 14, h ? 1.35f : 1.f);
    if (on > 0.01f) { c_.fillV(r, 14, a.alpha(0.20f * on), a.alpha(0.04f * on)); c_.stroke(r, 14, a.alpha(0.55f * on), 1.2f); }

    float ctl = f.kind == Kind::Action ? 78.f : f.kind == Kind::Toggle ? 46.f : f.kind == Kind::Value ? 138.f : 170.f;
    float cx = r.r() - 14 - ctl, cy = r.y + r.h / 2;
    float tw = cx - r.x - 28;

    // titolo, tasto rapido e preferito
    std::string name = L(f.it, f.en);
    auto k = s_.keys.find(f.id);
    bool cap = capture_ == i, fav = s_.favs.count(f.id) != 0;
    std::string key = cap ? L("premi un tasto", "press a key") : k != s_.keys.end() ? keyName(k->second) : "";
    float kw = key.empty() ? 24.f : c_.measure(key, 10.5f, 600) + 14;
    // lo spazio per tasto e stella si toglie al titolo solo quando ci sono
    float room = tw - (!key.empty() ? kw + 8 : h ? 28.f : 0.f) - (h ? 28.f : fav ? 26.f : 0.f);
    float ns = 14, nw = c_.measure(name, ns, 600) + 2;
    if (nw > room) { ns = std::max(12.f, ns * room / nw); nw = std::min(c_.measure(name, ns, 600) + 2, room); }
    c_.text(name, {r.x + 16, r.y + 11, nw, 20}, ns, usable ? kText : kMuted, 600);
    Rect kr{r.x + 16 + nw + 8, r.y + 12, kw, 18};
    if (!key.empty()) { c_.fill(kr, 5, cap ? a.alpha(0.35f) : Color{0, 0, 0, 0.26f}); c_.stroke(kr, 5, cap ? a : Color{1, 1, 1, 0.20f}); c_.text(key, kr, 10.5f, cap ? kText : kMuted, 600, Align::Center); }
    else if (h) c_.icon(kIcKey, {kr.x + 4, kr.y + 1, 16, 16}, hot(kr) ? kText : kFaint, 1.3f);
    if (click(kr)) { capture_ = cap ? -1 : i; if (edit_ != -1) commitEdit(true); }
    if (h || fav) {
        Rect sr{key.empty() && !h ? kr.x - 4 : kr.r() + 4, r.y + 11, 20, 20};
        c_.icon(kIcStar, {sr.x + 2, sr.y + 2, 16, 16}, fav ? a : hot(sr) ? kText : kFaint, fav ? 1.9f : 1.3f);
        if (click(sr)) { if (fav) s_.favs.erase(f.id); else s_.favs.insert(f.id); s_.save(); }
    }
    std::string desc = ready && !s.available ? L("Non presente in questa versione del gioco", "Not present in this version of the game") : L(f.itD, f.enD);
    // fuori dalla sua pagina una funzione deve dire a chi si riferisce ("Imposta limite" di chi?)
    if (page_ == kHome || !search_.empty()) desc = L(kCats[int(f.cat)].it, kCats[int(f.cat)].en) + "  \xC2\xB7  " + desc;
    c_.text(desc, {r.x + 16, r.y + 33, tw, r.h - 40}, 12, kMuted.alpha(0.95f), 400, Align::Left, true, false);

    // comandi
    if (f.kind == Kind::Action) {
        if (button({cx, cy - 15, ctl, 30}, L("Esegui", "Run"), false, nullptr, usable)) e_.trigger(i, 0);
    } else if (f.kind == Kind::Toggle) {
        if (toggleSwitch({cx, cy - 13, 46, 26}, s.on, hashOf(3, i), usable || s.on)) activate(i);
    } else {
        bool tv = f.kind == Kind::ToggleValue;
        float bx = cx;
        auto stepBtn = [&](Rect b, const char* ic, double d) {
            if (iconButton(b, ic, kMuted, 14)) {
                if (edit_ == i) commitEdit(true);
                val_[i] = std::clamp(std::round((val_[i] + d) * 100) / 100, f.min, f.max);
                s_.vals[f.id] = val_[i];
                s_.save();
                if (s.on) e_.setToggle(i, true, val_[i]);
            }
        };
        if (tv) { stepBtn({bx - 2, cy - 12, 20, 24}, kIcMinus, -f.step); bx += 20; }
        Rect fr{bx, cy - 16, tv ? 74.f : 88.f, 32};
        if (click(fr) && edit_ != i) startEdit(i, fmt(val_[i], f.step));
        bool enter = field(fr, i, fmt(val_[i], f.step), Align::Center);
        if (enter) { commitEdit(true); if (!tv) e_.trigger(i, val_[i]); }
        if (tv) {
            stepBtn({fr.r() + 1, cy - 12, 20, 24}, kIcPlus, f.step);
            if (toggleSwitch({r.r() - 60, cy - 13, 46, 26}, s.on, hashOf(3, i), usable || s.on)) { if (edit_ == i) commitEdit(true); activate(i); }
        } else {
            if (button({fr.r() + 8, cy - 16, 42, 32}, "", false, kIcCheck, usable)) { if (edit_ == i) commitEdit(true); e_.trigger(i, val_[i]); }
        }
        if (s.hasValue) c_.text(L("ora ", "now ") + fmt(s.value, std::floor(s.value) == s.value ? 1 : 0.1), {fr.x - 20, fr.b() + 2, fr.w + 40, 15}, 10.5f, kFaint, 600, Align::Center);
    }
}

void App::page(Rect r) {
    std::vector<int> ids;
    std::string title, sub, q = lower(search_);
    for (size_t i = 0; i < e_.features().size(); i++) {
        auto& f = e_.features()[i];
        bool ok = q.empty() ? int(f.cat) == page_
                            : lower(std::string(f.it) + " " + f.en + " " + f.itD + " " + f.enD + " " + f.id + " " + kCats[int(f.cat)].it + " " + kCats[int(f.cat)].en).find(q) != std::string::npos;
        if (ok) ids.push_back(int(i));
    }
    if (q.empty()) { title = L(kCats[page_].it, kCats[page_].en); sub = L(kCats[page_].itD, kCats[page_].enD); }
    else {
        title = L("Risultati", "Results");
        sub = ids.empty() ? L("Nessuna funzione corrisponde. Prova con «monete», «limite» o «velocità».", "No feature matches. Try “coins”, “limit” or “speed”.") : std::to_string(ids.size()) + L(" funzioni trovate", " features found");
    }
    c_.text(title, {r.x + 6, r.y - 2, r.w, 30}, 22, kText, 700);
    c_.text(sub, {r.x + 6, r.y + 27, r.w, 20}, 13, kMuted);
    Rect v{r.x, r.y + 56, r.w, r.h - 56};
    int cols = r.w > 1180 ? 3 : 2;
    float gap = 10, cw = (v.w - 12 - gap * (cols - 1)) / cols, ch = 80;
    int rows = (int(ids.size()) + cols - 1) / cols;
    scrollArea(v, rows * (ch + gap));
    c_.pushClip(v);
    clip_ = v;
    for (size_t n = 0; n < ids.size(); n++)
        card(ids[n], {v.x + (n % cols) * (cw + gap), v.y + (n / cols) * (ch + gap) - scroll_, cw, ch});
    c_.popClip();
}

// ------------------------------------------------------------------ panoramica

void App::vessel(Rect r, const char* name, const DrinkerView& d, Color a, Color b, float& shown, std::vector<const char*> ids) {
    c_.glass(r, 18);
    // il bicchiere: livello = alcol / limite
    Rect g{r.x + 16, r.y + 16, 84, r.h - 32};
    float t = d.present && d.max > 0 ? float(d.cur) / d.max : 0;
    shown += (t - shown) * std::min(1.f, dt_ * 5);
    float slosh = 2.2f + std::min(6.f, std::fabs(t - shown) * 60);
    c_.fillV(g, 14, {0, 0, 0, 0.30f}, {0, 0, 0, 0.18f});
    c_.liquid(g.inset(3), 11, shown, time_ * 2.1f, slosh, a, b);
    c_.fillV({g.x + 9, g.y + 10, 6, g.h - 34}, 3, {1, 1, 1, 0.42f}, {1, 1, 1, 0.04f});
    c_.strokeV(g, 14, {1, 1, 1, 0.55f}, {1, 1, 1, 0.16f}, 1.4f);
    for (int i = 1; i < 4; i++) c_.line(g.r() - 14, g.y + g.h * i / 4, g.r() - 6, g.y + g.h * i / 4, {1, 1, 1, 0.35f}, 1);

    float x = g.r() + 20, w = r.r() - x - 16;
    c_.text(name, {x, r.y + 14, w, 20}, 14, kMuted, 600);
    if (!d.present) {
        c_.text("\xE2\x80\x94", {x, r.y + 32, w, 44}, 34, kFaint, 700);
        c_.text(L("Entra in una sfida per vederlo", "Enter a match to see this"), {x, r.y + 78, w, 20}, 12.5f, kFaint);
    } else {
        std::string cur = std::to_string(d.cur);
        float cwid = c_.measure(cur, 38, 700);
        c_.text(cur, {x, r.y + 30, cwid + 4, 48}, 38, kText, 700);
        c_.text("/ " + std::to_string(d.max), {x + cwid + 8, r.y + 42, 120, 32}, 18, kMuted, 600);
        std::string s = std::to_string(int(std::lround(t * 100))) + "%   TP " + std::to_string(d.tp);
        c_.text(s, {x, r.y + 78, w, 20}, 12.5f, kMuted, 600);
        if (d.busted) { Rect p{r.r() - 80, r.y + 14, 64, 22}; c_.fill(p, 11, kBad.alpha(0.9f)); c_.text("BUST", p, 11.5f, Color::hex(0x1C0E18), 700, Align::Center); }
    }
    // azioni rapide su due colonne
    float bw = (w - 8) / 2;
    for (size_t n = 0; n < ids.size(); n++) {
        int i = e_.find(ids[n]);
        if (i < 0) continue;
        auto& f = e_.features()[i];
        bool on = size_t(i) < st_.f.size() && st_.f[i].on;
        bool av = size_t(i) < st_.f.size() && st_.f[i].available;
        Rect q{x + (n % 2) * (bw + 8), r.b() - 80 + (n / 2) * 34, bw, 29};
        if (button(q, L(f.it, f.en), on, nullptr, av || on)) activate(i);
    }
}

void App::home(Rect r) {
    float vw = (r.w - 10) / 2, vh = 204;
    vessel({r.x, r.y, vw, vh}, "Femme", st_.femme, kRose, kRoseDeep, femmeLvl_, {"femme.max", "femme.brink", "femme.zero", "femme.freeze"});
    vessel({r.x + vw + 10, r.y, vw, vh}, L("Tu", "You").c_str(), st_.player, kIce, kIceDeep, playerLvl_, {"player.zero", "player.god", "player.nobust", "player.freeze"});

    // statistiche in un unico pannello
    Rect s{r.x, r.y + vh + 10, r.w, 72};
    c_.glass(s, 16);
    struct { std::string n, v; } st[] = {
        {L("Monete", "Coins"), grouped(st_.coins)}, {"LP", std::to_string(st_.lp) + " / " + std::to_string(st_.maxLp)}, {L("Livello", "Level"), std::to_string(st_.level)},
        {"XP", grouped(st_.xp)}, {L("Limite", "Limit"), std::to_string(st_.alcoholMax)}, {"Round", std::to_string(st_.round)},
        {"Gauge", std::to_string(st_.gauge) + " / " + std::to_string(st_.gaugeMax)}};
    float sw = s.w / std::size(st);
    for (size_t i = 0; i < std::size(st); i++) {
        float x = s.x + i * sw;
        if (i) c_.line(x, s.y + 18, x, s.b() - 18, {1, 1, 1, 0.12f});
        c_.text(st[i].n, {x + 16, s.y + 13, sw - 20, 18}, 12, kMuted, 600);
        c_.text(st_.hasProgress ? st[i].v : "\xE2\x80\x94", {x + 16, s.y + 31, sw - 20, 28}, 19, st_.hasProgress ? kText : kFaint, 700);
    }

    float y = s.b() + 10, h = r.b() - y;
    float lw = r.w * 0.62f - 5;
    // preferiti
    Rect f{r.x, y, lw, h};
    c_.text(L("Preferiti", "Favourites"), {f.x + 6, f.y + 2, 200, 24}, 15, kText, 700);
    std::vector<int> ids;
    for (size_t i = 0; i < e_.features().size(); i++) if (s_.favs.count(e_.features()[i].id) || (i < st_.f.size() && st_.f[i].on)) ids.push_back(int(i));
    Rect v{f.x, f.y + 32, f.w, f.h - 32};
    if (ids.empty()) c_.text(L("Passa su una funzione e tocca la stella: la ritrovi qui.", "Hover a feature and tap the star to pin it here."), {v.x + 6, v.y, v.w, 24}, 13, kFaint);
    float ch = 72;
    scrollArea(v, ids.size() * (ch + 8));
    c_.pushClip(v);
    clip_ = v;
    for (size_t n = 0; n < ids.size(); n++) card(ids[n], {v.x, v.y + n * (ch + 8) - scroll_, v.w - 12, ch});
    c_.popClip();
    clip_ = {0, 0, W_, H_};

    // tavolo: cosa contiene ogni bicchiere
    Rect t{r.x + lw + 10, y, r.w - lw - 10, h};
    c_.glass(t, 16);
    c_.text(L("Sul tavolo", "On the table"), {t.x + 16, t.y + 10, t.w - 32, 24}, 15, kText, 700);
    if (st_.glasses.empty()) {
        c_.text(L("Nessun bicchiere. Quando ne compare uno, qui vedi quanto alcol contiene.", "No glasses. When one shows up, its alcohol appears here."), {t.x + 16, t.y + 40, t.w - 32, 60}, 12.5f, kFaint, 400, Align::Left, true, false);
        return;
    }
    float gw = (t.w - 32 - 16) / 3, gh = 74;
    c_.pushClip({t.x, t.y + 38, t.w, t.h - 44});
    for (size_t i = 0; i < st_.glasses.size(); i++) {
        auto& gl = st_.glasses[i];
        Rect q{t.x + 16 + (i % 3) * (gw + 8), t.y + 42 + (i / 3) * (gh + 8), gw, gh};
        if (q.y > t.b()) break;
        c_.fill(q, 11, {0, 0, 0, 0.24f});
        c_.liquid(q.inset(2), 9, std::clamp(gl.alcohol / 16.f, 0.05f, 0.95f), time_ * 1.6f + i, 1.4f, accent().alpha(0.75f), Color::mix(accent(), {0, 0, 0, 1}, 0.5f).alpha(0.75f));
        c_.strokeV(q, 11, {1, 1, 1, 0.42f}, {1, 1, 1, 0.10f});
        c_.text(std::to_string(gl.alcohol), {q.x, q.y + 10, q.w, 32}, 24, kText, 700, Align::Center);
        c_.text("TP " + std::to_string(gl.tp), {q.x, q.y + 44, q.w, 18}, 11.5f, kText.alpha(0.8f), 600, Align::Center);
    }
    c_.popClip();
}

// ------------------------------------------------------------------ impostazioni

void App::settings(Rect r) {
    c_.text(L("Impostazioni", "Settings"), {r.x + 6, r.y - 2, r.w, 30}, 22, kText, 700);
    c_.text(L("Aspetto, tasti e versione del gioco", "Appearance, keys and game version"), {r.x + 6, r.y + 27, r.w, 20}, 13, kMuted);
    float y = r.y + 56, w = (r.w - 10) / 2;
    Rect a{r.x, y, w, 262}, b{r.x + w + 10, y, w, 262};
    c_.glass(a, 16);
    c_.glass(b, 16);
    bool changed = false;
    auto row = [&](Rect p, int n, const std::string& t) { Rect q{p.x + 18, p.y + 48 + n * 42, p.w - 36, 36}; c_.text(t, q, 13.5f, kText, 600); return q; };

    c_.text(L("Aspetto", "Appearance"), {a.x + 18, a.y + 12, 200, 24}, 15, kText, 700);
    Rect q = row(a, 0, L("Lingua", "Language"));
    if (button({q.r() - 164, q.y + 3, 78, 30}, "Italiano", s_.italian)) s_.italian = true, changed = true;
    if (button({q.r() - 78, q.y + 3, 78, 30}, "English", !s_.italian)) s_.italian = false, changed = true;
    q = row(a, 1, L("Colore", "Colour"));
    for (int i = 0; i < int(std::size(kAccents)); i++) {
        float cx = q.r() - 14 - (std::size(kAccents) - 1 - i) * 34.f, cy = q.y + 18;
        if (s_.accent == i) c_.circle(cx, cy, 13, {1, 1, 1, 0.9f}), c_.circle(cx, cy, 11, Color::hex(0x2A1630));
        c_.circle(cx, cy, 9, Color::hex(kAccents[i]));
        if (click({cx - 15, cy - 15, 30, 30})) s_.accent = i, changed = true;
    }
    q = row(a, 2, L("Opacità del vetro", "Glass opacity"));
    Rect sl{q.r() - 180, q.y + 8, 180, 20};
    float t = (s_.tint - 0.2f) / 0.8f;
    c_.fill({sl.x, sl.y + 7, sl.w, 6}, 3, {0, 0, 0, 0.32f});
    c_.fill({sl.x, sl.y + 7, sl.w * t, 6}, 3, accent());
    c_.circle(sl.x + sl.w * t, sl.y + 10, 8, {1, 1, 1, 0.95f});
    static bool drag = false;
    if (click(sl)) drag = true;
    if (drag) { s_.tint = 0.2f + 0.8f * std::clamp((in_->x - sl.x) / sl.w, 0.f, 1.f); if (!in_->down) drag = false, changed = true; }
    q = row(a, 3, L("Sempre in primo piano", "Always on top"));
    if (toggleSwitch({q.r() - 46, q.y + 5, 46, 26}, s_.topmost, hashOf(4, 0), true)) s_.topmost = !s_.topmost, changed = true;
    q = row(a, 4, L("Mostra o nascondi il menu", "Show or hide the menu"));
    Rect kr{q.r() - 50, q.y + 6, 50, 24};
    c_.fill(kr, 6, {0, 0, 0, 0.26f}); c_.stroke(kr, 6, {1, 1, 1, 0.22f}); c_.text(keyName(s_.menuKey), kr, 12, kText, 600, Align::Center);

    c_.text(L("Versione del gioco", "Game version"), {b.x + 18, b.y + 12, 260, 24}, 15, kText, 700);
    bool ok = st_.status == Game::Status::Ready;
    std::string source = st_.source == Profile::Source::Reflection ? L("letti ora dal gioco", "read from the game just now")
                       : st_.source == Profile::Source::Cache ? L("già letti, dalla cache", "read earlier, from cache")
                       : st_.source == Profile::Source::Builtin ? L("tabella interna", "built-in table") : "\xE2\x80\x94";
    auto info = [&](int n, const std::string& k, const std::string& v, Color c) {
        Rect p{b.x + 18, b.y + 46 + n * 27, b.w - 36, 26};
        c_.text(k, p, 13, kMuted, 600);
        c_.text(v, {p.x + 110, p.y, p.w - 110, p.h}, 13, c, 600, Align::Right);
    };
    info(0, "Build", ok ? st_.build : "\xE2\x80\x94", kText);
    info(1, "Offset", ok ? source : "\xE2\x80\x94", kText);
    info(2, L("Campi", "Fields"), ok ? std::to_string(st_.fields) + (st_.missing ? "  (" + std::to_string(st_.missing) + L(" mancanti)", " missing)") : "") : "\xE2\x80\x94", ok && st_.missing ? accent() : kText);
    info(3, L("Funzioni di gioco", "Game functions"), ok ? (st_.calls ? std::to_string(st_.functions) : L("non chiamabili", "not callable")) : "\xE2\x80\x94", ok && !st_.calls ? accent() : kText);
    if (!st_.detail.empty()) info(4, L("Dettaglio", "Detail"), st_.detail, kBad);
    if (button({b.x + 18, b.b() - 80, b.w - 36, 32}, L("Rileggi gli offset", "Read offsets again"), true, nullptr, ok)) e_.resolveAgain();
    c_.text(L("Quando il gioco si aggiorna succede da solo.", "This happens by itself when the game updates."), {b.x + 18, b.b() - 40, b.w - 36, 24}, 12, kFaint, 400, Align::Center);

    // registro
    Rect l{r.x, a.b() + 10, r.w, r.b() - a.b() - 10};
    c_.glass(l, 16);
    c_.text(L("Registro", "Log"), {l.x + 18, l.y + 10, 200, 24}, 15, kText, 700);
    c_.pushClip({l.x, l.y + 38, l.w, l.h - 46});
    auto logs = e_.logs();
    float ly = l.b() - 28;
    for (size_t i = logs.size(); i-- > 0 && ly > l.y + 30; ly -= 20) c_.text(logs[i].text, {l.x + 18, ly, l.w - 36, 20}, 12, logs[i].error ? kBad : kMuted);
    c_.popClip();

    if (changed) { e_.italian = s_.italian; s_.save(); if (onSettings) onSettings(); }
}

void App::toasts(float w, float h) {
    float y = h - 24;
    for (size_t n = toasts_.size(); n-- > 0;) {
        auto& t = toasts_[n];
        t.age += dt_;
        float life = t.err ? 5.f : 2.6f;
        float k = std::min({1.f, t.age * 7, (life - t.age) * 4});
        if (k <= 0) continue;
        float tw = std::min(460.f, c_.measure(t.t, 13, 600) + 44);
        y -= 40;
        Rect r{w - 24 - tw, y + (1 - k) * 8, tw, 34};
        c_.fill(r, 17, Color::hex(0x2A1630, 0.94f * k));
        c_.strokeV(r, 17, {1, 1, 1, 0.42f * k}, {1, 1, 1, 0.10f * k});
        c_.circle(r.x + 17, r.y + 17, 4, (t.err ? kBad : kGood).alpha(k));
        c_.text(t.t, {r.x + 30, r.y, tw - 42, r.h}, 13, kText.alpha(k), 600);
    }
    toasts_.erase(std::remove_if(toasts_.begin(), toasts_.end(), [](const Toast& t) { return t.age > (t.err ? 5.f : 2.6f); }), toasts_.end());
}
