// Klangbänke als Text: "id=wert" setzt einen Parameter, "quelle>ziel:betrag" steckt ein Kabel, "M1:Name" benennt ein Makro.
// Wer einen Effekt, Oszillator oder Filter 2 anfasst, schaltet ihn damit ein.
#pragma once
#include <cstdlib>
#include "synthparams.h"

namespace mr
{
struct Preset { const char *name, *category, *data; };

struct PresetValues
{
    std::array<float, sy::total> v {};
    std::array<std::string, sy::numMacro> macroNames;
    std::string error;
    void set (const char* id, float x) { const int i = sy::indexOf (id); if (i >= 0) v[(size_t) i] = x; }
    float get (const char* id) const { const int i = sy::indexOf (id); return i >= 0 ? v[(size_t) i] : 0.0f; }
};

inline int cableSource (const std::string& s)
{
    if (s.size() == 2 && s[1] >= '1' && s[1] <= '8') { const int n = s[1] - '1'; if (s[0] == 'h' && n < sy::numEnv) return sy::sEnv1 + n; if (s[0] == 'l' && n < sy::numLfo) return sy::sLfo1 + n; if (s[0] == 'm') return sy::sMacro1 + n; }
    if (s == "vel") return sy::sVel;
    if (s == "key") return sy::sKey;
    if (s == "rnd") return sy::sRandom;
    if (s == "rad") return sy::sWheel;
    if (s == "druck") return sy::sPressure;
    return -1;
}

inline PresetValues parsePreset (const char* data)
{
    PresetValues p; const auto& d = sy::defs();
    for (int i = 0; i < sy::total; ++i) p.v[(size_t) i] = d[(size_t) i].def;
    int slot = 0; bool usesMacro = false; std::vector<std::string> seen;
    auto cable = [&] (int src, int dst, float amt)
    {
        if (src < 0 || dst < 0 || slot >= sy::numSlots) { p.error += " Kabel"; return; }
        p.v[(size_t) sy::slot (slot, sy::mSrc)] = (float) src; p.v[(size_t) sy::slot (slot, sy::mDst)] = (float) dst; p.v[(size_t) sy::slot (slot, sy::mAmt)] = amt; ++slot;
        usesMacro |= src >= sy::sMacro1 && src < sy::sMacro1 + 4;
    };
    const std::string all (data);
    for (size_t a = 0; a < all.size();)
    {
        size_t b = all.find (' ', a); if (b == std::string::npos) b = all.size();
        const std::string t = all.substr (a, b - a); a = b + 1;
        if (t.empty()) continue;
        if (t[0] == 'M' && t.size() > 3 && t[2] == ':') { std::string n = t.substr (3); for (auto& c : n) if (c == '_') c = ' '; p.macroNames[(size_t) clamp (t[1] - '1', 0, 7)] = n; continue; }
        if (const size_t g = t.find ('>'); g != std::string::npos)
        {
            const size_t c = t.find (':', g); const int dst = sy::indexOf (t.substr (g + 1, c - g - 1));
            if (dst < 0 || c == std::string::npos) p.error += " " + t; else cable (cableSource (t.substr (0, g)), dst, (float) std::atof (t.c_str() + c + 1));
            seen.push_back (t.substr (g + 1, 2)); continue;
        }
        const size_t e = t.find ('='); const int i = e == std::string::npos ? -1 : sy::indexOf (t.substr (0, e));
        if (i < 0) { p.error += " " + t; continue; }
        const float x = (float) std::atof (t.c_str() + e + 1);
        if (x < d[(size_t) i].lo || x > d[(size_t) i].hi) p.error += " Bereich:" + t;
        p.v[(size_t) i] = x; seen.push_back (t.substr (0, e));
    }
    auto touched = [&] (const std::string& prefix, const std::string& except) { bool any = false; for (auto& s : seen) { if (s == except) return false; any |= s.compare (0, prefix.size(), prefix) == 0; } return any; };
    for (const char* x : { "v_", "k_", "t_", "c_", "p_", "e_", "r_", "d_", "b_" }) if (touched (x, std::string (x) + "an")) p.set ((std::string (x) + "an").c_str(), 1);
    for (const char* x : { "o2", "o3" }) if (touched (std::string (x) + "_", std::string (x) + "_typ")) p.set ((std::string (x) + "_typ").c_str(), sy::eTable);
    if (touched ("f2_", "f2_mix")) p.set ("f2_mix", 1);

    if (! usesMacro)
    {   // Grundbelegung, damit jeder Klang vier brauchbare Makros hat
        if (p.get ("v_an") < 0.5f) { p.set ("v_an", 1); p.set ("v_menge", 0); p.set ("v_mix", 0); }
        if (p.get ("r_an") < 0.5f) { p.set ("r_an", 1); p.set ("r_mix", 0); }
        const char* n[] = { "Öffnen", "Länge", "Schmutz", "Raum" }; for (size_t i = 0; i < 4; ++i) p.macroNames[i] = n[i];
        const bool highpass = p.get ("f1_typ") == 3 || p.get ("f1_typ") == 4;
        cable (sy::sMacro1, sy::indexOf ("f1_freq"), highpass ? -0.4f : 0.4f);
        cable (sy::sMacro1 + 1, sy::indexOf ("h1_d"), 0.3f); cable (sy::sMacro1 + 1, sy::indexOf ("h2_d"), 0.3f);
        cable (sy::sMacro1 + 2, sy::indexOf ("v_menge"), 0.5f); cable (sy::sMacro1 + 2, sy::indexOf ("v_mix"), 1.0f);
        cable (sy::sMacro1 + 3, sy::indexOf ("r_mix"), 0.6f);
    }
    return p;
}

namespace bank
{
    inline const std::vector<Preset>& strom()
    {
        static const std::vector<Preset> p {
#include "../bank/strom.inl"
        };
        return p;
    }
    inline const std::vector<Preset>& halle()
    {
        static const std::vector<Preset> p {
#include "../bank/halle.inl"
        };
        return p;
    }
    inline const std::vector<Preset>& walze()
    {
        static const std::vector<Preset> p {
#include "../bank/walze.inl"
        };
        return p;
    }
    /** Gemessener Ausgleich in dB, damit alle Klänge einer Bank gleich laut sind (tools/preset_levels.cpp). */
    inline float trimDb (char which, int index)
    {
        static const std::vector<float> s {
#include "../bank/strom_pegel.inl"
        }, h {
#include "../bank/halle_pegel.inl"
        }, w {
#include "../bank/walze_pegel.inl"
        };
        const auto& t = which == 's' ? s : which == 'h' ? h : w;
        return index >= 0 && index < (int) t.size() ? t[(size_t) index] : 0.0f;
    }
    inline const std::vector<Preset>& of (char which) { return which == 's' ? strom() : which == 'h' ? halle() : walze(); }
    inline PresetValues load (char which, int index)
    {
        auto v = parsePreset (of (which)[(size_t) index].data); v.v[(size_t) sy::glob (sy::gOutput)] = trimDb (which, index);
        return v;
    }
}
} // namespace mr
