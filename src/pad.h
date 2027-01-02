#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
// What the controller does: every button has a freely chosen action, both sticks a task and a speed.
// The numbers follow SDL_GamepadButton; the two triggers, which SDL treats as axes, come after them.
enum PadAction { A_NONE, A_CLICK, A_RCLICK, A_ENTER, A_ESC, A_GAMEMENU, A_SETTINGS, A_UP, A_DOWN, A_LEFT, A_RIGHT, A_PGUP, A_PGDN, A_SLOW, A_DATE, A_AUTO, A_AUTOALL, A_COUNT };
enum StickTask { K_POINTER, K_WALK, K_OFF, K_COUNT };
struct PadMap {
    static constexpr int kButtons = 23, kLT = 21, kRT = 22, kBack = 4, kStart = 6;
    // settings.ini keeps names instead of numbers, so that later versions can add actions anywhere
    static const char* actionId(int a) { static const char* const n[A_COUNT] = {"none", "click", "rightclick", "enter", "escape", "gamemenu", "settings", "up", "down", "left", "right", "pageup", "pagedown", "slow", "date", "autoround", "autofight"}; return n[a]; }
    static const char* buttonId(int b) { static const char* const n[kButtons] = {"a", "b", "x", "y", "back", "guide", "start", "l3", "r3", "lb", "rb", "up", "down", "left", "right", "misc", "r4", "l4", "r5", "l5", "touchpad", "lt", "rt"}; return n[b]; }
    int act[kButtons]; int task[2], speed[2], dead, curve, layout = 1; // layout: which defaults a settings file was written with; speed 1-20 in steps of 50 game pixels per second, dead zone in percent, curve 1 = fine near the centre
    PadMap() { reset(); }
    void reset() {
        for (int& a : act) a = A_NONE;
        act[0] = A_CLICK; act[1] = A_ESC; act[2] = A_ENTER; act[3] = A_RCLICK; act[kBack] = A_SETTINGS; act[kStart] = A_GAMEMENU; act[7] = A_DATE; act[8] = A_AUTOALL; act[9] = A_SLOW; act[10] = A_AUTO; act[11] = A_UP; act[12] = A_DOWN; act[13] = A_LEFT; act[14] = A_RIGHT; act[kLT] = A_RCLICK; act[kRT] = A_CLICK;
        task[0] = task[1] = K_POINTER; speed[0] = 10; speed[1] = 4; dead = 15; curve = 1;
    }
    // After reading settings.ini: buttons that still have the defaults from before 0.8.5 get the new ones, own choices stay.
    void upgrade() { if (layout < 2) { const PadMap now; const int was[][2] = {{1, A_RCLICK}, {3, A_GAMEMENU}, {8, A_ESC}, {9, A_PGUP}, {10, A_PGDN}}; for (auto& w : was) if (act[w[0]] == w[1]) act[w[0]] = now.act[w[0]]; } layout = 2; }
    bool load(const std::string& k, const std::string& v) {
        if (k.compare(0, 4, "pad_") != 0) return false; std::string n = k.substr(4); int i = atoi(v.c_str());
        for (int b = 0; b < kButtons; b++) if (n == buttonId(b)) { for (int a = 0; a < A_COUNT; a++) if (v == actionId(a)) act[b] = a; return true; }
        if (n == "stick_l") task[0] = std::clamp(i, 0, K_COUNT - 1); else if (n == "stick_r") task[1] = std::clamp(i, 0, K_COUNT - 1); else if (n == "speed_l") speed[0] = std::clamp(i, 1, 20); else if (n == "speed_r") speed[1] = std::clamp(i, 1, 20);
        else if (n == "deadzone") dead = std::clamp(i, 5, 50); else if (n == "curve") curve = i != 0; else if (n == "layout") layout = i;
        return true;
    }
    std::string save() const {
        std::string s; for (int b = 0; b < kButtons; b++) s += std::string("pad_") + buttonId(b) + "=" + actionId(act[b]) + "\n";
        auto num = [&](const char* k, int v) { s += std::string("pad_") + k + "=" + std::to_string(v) + "\n"; };
        num("layout", layout); num("stick_l", task[0]); num("stick_r", task[1]); num("speed_l", speed[0]); num("speed_r", speed[1]); num("deadzone", dead); num("curve", curve); return s;
    }
    // Back and Start together always open the settings, so no assignment can lock anybody out.
    static bool rescue(uint32_t held, int pressed) { return (pressed == kBack && (held >> kStart & 1)) || (pressed == kStart && (held >> kBack & 1)); }
    // Stick position (-1..1) to pointer movement in game pixels per second.
    void move(int stick, float x, float y, bool slow, float& vx, float& vy) const {
        float len = std::hypot(x, y), d = dead / 100.f; if (task[stick] != K_POINTER || len <= d) return;
        float f = std::min(1.f, (len - d) / (0.95f - d)); if (curve) f *= f; f *= speed[stick] * 50.f * (slow ? 0.25f : 1.f) / len; vx += x * f; vy += y * f;
    }
    // Stick position to walking directions (1 up, 2 down, 4 left, 8 right), eight equal sectors.
    static int dirs(float x, float y, float dead) {
        if (std::hypot(x, y) < std::max(dead, 0.4f)) return 0; float ax = std::fabs(x), ay = std::fabs(y); int r = 0;
        if (ay > ax * 0.4142f) r |= y < 0 ? 1 : 2; if (ax > ay * 0.4142f) r |= x < 0 ? 4 : 8; return r;
    }
    int walking(uint32_t held) const { int r = 0; for (int b = 0; b < kButtons; b++) if (held >> b & 1) { int a = act[b]; r |= a == A_UP ? 1 : a == A_DOWN ? 2 : a == A_LEFT ? 4 : a == A_RIGHT ? 8 : 0; } return r; }
    bool holding(uint32_t held, int a) const { for (int b = 0; b < kButtons; b++) if ((held >> b & 1) && act[b] == a) return true; return false; }
};
