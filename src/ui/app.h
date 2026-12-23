#pragma once
#include <functional>

#include "../game/features.h"
#include "canvas.h"

struct Input {
    float x = -1, y = -1, wheel = 0;
    bool down = false, clicked = false, rclicked = false;
    std::wstring chars;  // testo digitato in questo frame
    int key = 0;         // ultimo tasto speciale (VK_*)
};

struct Settings {
    bool italian = true, topmost = true;
    int accent = 0;
    float tint = 0.62f;  // quanto il vetro copre cio' che sta dietro
    int menuKey = VK_INSERT;
    std::map<std::string, int> keys;     // funzione -> tasto virtuale
    std::map<std::string, double> vals;  // funzione -> ultimo numero scelto
    std::set<std::string> favs;
    void load();
    void save() const;
};

std::string keyName(int vk);

class App {
public:
    App(Engine& e, Canvas& c, Settings& s) : e_(e), c_(c), s_(s) { val_.resize(e.features().size()); reloadValues(); }
    void frame(float w, float h, Input& in, bool backdrop);
    bool isDrag(float x, float y) const;       // zona della barra del titolo trascinabile
    bool wantsKeys() const { return edit_ != -1 || capture_ != -1; }
    void fire(int feature);                     // da hotkey
    void toast(const std::string& t, bool err);

    // richieste verso la finestra
    std::function<void()> onClose, onMinimize, onSettings;

private:
    enum { kHome = -1, kSettings = -2 };
    static constexpr int kSearchEdit = -2;

    void reloadValues();
    void sidebar(Rect r);
    void titlebar(Rect r);
    void home(Rect r);
    void page(Rect r);
    void settings(Rect r);
    void card(int i, Rect r);
    void vessel(Rect r, const char* name, const DrinkerView& d, Color a, Color b, float& shown, std::vector<const char*> ids);
    void toasts(float w, float h);
    bool button(Rect r, const std::string& label, bool primary = false, const char* icon = nullptr, bool enabled = true);
    bool iconButton(Rect r, const char* icon, Color c, float size = 16);
    bool toggleSwitch(Rect r, bool on, u64 id, bool enabled);
    bool field(Rect r, int id, std::string shown, Align a);
    float anim(u64 id, float target, float speed = 14);
    bool hot(Rect r) const { return in_->x >= 0 && r.has(in_->x, in_->y) && clip_.has(in_->x, in_->y); }
    bool click(Rect r) const { return in_->clicked && hot(r); }
    void startEdit(int id, const std::string& text);
    void commitEdit(bool apply);
    std::string L(const char* it, const char* en) const { return s_.italian ? it : en; }
    std::string fmt(double v, double step) const;
    void activate(int i);
    void scrollArea(Rect r, float content);
    Color accent() const;

    Engine& e_;
    Canvas& c_;
    Settings& s_;
    Input* in_ = nullptr;
    Snapshot st_;
    std::vector<double> val_;
    std::map<u64, float> an_;
    int page_ = kHome, edit_ = -1, capture_ = -1;
    std::string buf_, search_;
    bool selectAll_ = false;
    float scroll_ = 0, target_ = 0, dt_ = 0.016f, time_ = 0, W_ = 0, H_ = 0;
    float femmeLvl_ = 0, playerLvl_ = 0;
    Rect clip_;
    ULONGLONG last_ = 0;
    std::vector<Rect> noDrag_;
    struct Toast { std::string t; bool err; float age; };
    std::vector<Toast> toasts_;
    u64 logSeen_ = 0;
};
