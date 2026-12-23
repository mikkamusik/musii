// Parameterliste der Synth-Engine. Reihenfolge = Index, daraus entstehen Host-Parameter, Presets und Oberfläche
#pragma once
#include "partials.h"
#include "voicefilter.h"
#include "wavetable.h"
#include "fx.h"

namespace mr
{
struct ParamDef
{
    enum Kind { linear, logarithmic, cubic, integer, choice };
    std::string id, name, unit;
    Kind kind = linear;
    float lo = 0, hi = 1, def = 0;
    std::vector<const char*> choices;

    float toReal (float n) const
    {
        n = clamp (n, 0.0f, 1.0f);
        switch (kind)
        {
            case logarithmic: return lo * std::pow (hi / lo, n);
            case cubic:       return lo + (hi - lo) * n * n * n;
            case integer: case choice: return std::round (lo + (hi - lo) * n);
            default:          return lo + (hi - lo) * n;
        }
    }
    float toNorm (float r) const
    {
        r = clamp (r, lo, hi);
        if (hi <= lo) return 0.0f;
        switch (kind)
        {
            case logarithmic: return std::log (r / lo) / std::log (hi / lo);
            case cubic:       return std::cbrt ((r - lo) / (hi - lo));
            default:          return (r - lo) / (hi - lo);
        }
    }
    bool modulatable() const { return kind != choice; }
};

namespace sy
{
    enum Osc  { oEngine, oSource, oPos, oForm, oExtra, oMove, oOct, oSemi, oFine, oUnison, oDetune, oSpread, oLevel, oPan, oRoute, oscParams };
    enum Flt  { fType, fCut, fRes, fDrive, fKey, fEnv, fMix, fltParams };
    enum Env  { eAtt, eHold, eDec, eSus, eRel, eCurve, envParams };
    enum Lfo  { lShape, lSync, lHz, lDiv, lMode, lPhase, lfoParams };
    enum Slot { mSrc, mDst, mAmt, slotParams };
    enum Glob { gVolume, gVoices, gGlide, gBend, gChord, gVel, gDrift, gRouting, gTranspose, gTune, gSweep, gOutput, globParams };
    enum Fx   { xDriveOn, xDriveType, xDriveAmt, xDriveTone, xDriveMix, xGritOn, xGritRate, xGritBits, xGritMix,
                xToneOn, xToneLow, xToneFreq, xToneMid, xToneHigh, xChoOn, xChoRate, xChoDepth, xChoMix,
                xPhaOn, xPhaRate, xPhaDepth, xPhaFb, xPhaMix, xEchoOn, xEchoDiv, xEchoFb, xEchoTone, xEchoCross, xEchoMix,
                xHallOn, xHallDecay, xHallSize, xHallPre, xHallDamp, xHallLow, xHallMix, xPressOn, xPressAmt, xPressSpeed, xPressMix,
                xWidthOn, xWidthAmt, xWidthMono, xLimOn, xLimGain, xLimCeil, fxParams };

    inline constexpr int numOsc = 3, numFlt = 2, numEnv = 4, numLfo = 4, numMacro = 8, numSlots = 16, numFx = 10;
    inline constexpr int fltBase = numOsc * oscParams, envBase = fltBase + numFlt * fltParams, lfoBase = envBase + numEnv * envParams,
                         macroBase = lfoBase + numLfo * lfoParams, slotBase = macroBase + numMacro, globBase = slotBase + numSlots * slotParams,
                         fxBase = globBase + globParams, total = fxBase + fxParams;

    constexpr int osc (int i, int p)  { return i * oscParams + p; }
    constexpr int flt (int i, int p)  { return fltBase + i * fltParams + p; }
    constexpr int env (int i, int p)  { return envBase + i * envParams + p; }
    constexpr int lfo (int i, int p)  { return lfoBase + i * lfoParams + p; }
    constexpr int macro (int i)       { return macroBase + i; }
    constexpr int slot (int i, int p) { return slotBase + i * slotParams + p; }
    constexpr int glob (int p)        { return globBase + p; }
    constexpr int fx (int p)          { return fxBase + p; }

    enum Engine { eOff, eTable, ePartials, eString, eGrains, eSample, eNoise };

    inline const std::vector<const char*>& engineNames()  { static const std::vector<const char*> n { "Aus", "Wellentisch", "Obertöne", "Saite", "Körner", "Datei", "Rauschen" }; return n; }
    inline const std::vector<const char*>& stringNames()  { static const std::vector<const char*> n { "Flügel", "Rave-Klavier", "Stahlzunge", "Zupfsaite", "Holzstab", "Moll-Glocke" }; return n; }
    inline const std::vector<const char*>& textureNames() { static const std::vector<const char*> n { "Chorfläche", "Metallregen", "Funkstrecke", "Maschinenhalle" }; return n; }
    inline const std::vector<const char*>& sourceNames()
    {
        static const std::vector<const char*> n { "-", "Hülle 1", "Hülle 2", "Hülle 3", "Hülle 4", "LFO 1", "LFO 2", "LFO 3", "LFO 4",
            "Makro 1", "Makro 2", "Makro 3", "Makro 4", "Makro 5", "Makro 6", "Makro 7", "Makro 8", "Anschlag", "Tonhöhe", "Zufall", "Modrad", "Druck" };
        return n;
    }
    enum Source { sNone, sEnv1, sLfo1 = 5, sMacro1 = 9, sVel = 17, sKey, sRandom, sWheel, sPressure, numSources };

    inline const std::vector<const char*>& divisionNames() { static const std::vector<const char*> n { "8 Takte", "4 Takte", "2 Takte", "1 Takt", "1/2.", "1/2", "1/2T", "1/4.", "1/4", "1/4T", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T", "1/32" }; return n; }
    inline double divisionBeats (int i) { static const double b[] = { 32, 16, 8, 4, 3, 2, 4.0 / 3, 1.5, 1, 2.0 / 3, 0.75, 0.5, 1.0 / 3, 0.375, 0.25, 1.0 / 6, 0.125 }; return b[clamp (i, 0, 16)]; }
    inline const std::vector<const char*>& lfoShapes()    { static const std::vector<const char*> n { "Sinus", "Dreieck", "Säge ab", "Säge auf", "Rechteck", "Zufall", "Zufall glatt", "Gezeichnet" }; return n; }
    inline const std::vector<const char*>& chordNames()   { static const std::vector<const char*> n { "Aus", "Moll", "Dur", "Moll 7", "Dur 7", "Moll 9", "Sus 4", "Quinte", "Oktave", "Moll + Oktave", "Quarten" }; return n; }
    inline const std::vector<int>& chordOffsets (int i)
    {
        static const std::vector<std::vector<int>> c { { 0 }, { 0, 3, 7 }, { 0, 4, 7 }, { 0, 3, 7, 10 }, { 0, 4, 7, 11 }, { 0, 3, 7, 10, 14 }, { 0, 5, 7 }, { 0, 7 }, { 0, 12 }, { 0, 3, 7, 12 }, { 0, 5, 10, 15 } };
        return c[(size_t) clamp (i, 0, (int) c.size() - 1)];
    }
    inline const std::vector<const char*>& fxNames()      { static const std::vector<const char*> n { "Verzerrer", "Körnung", "Klang", "Chorus", "Phaser", "Echo", "Hall", "Presse", "Breite", "Begrenzer" }; return n; }
    inline constexpr int fxOnParam[numFx] = { xDriveOn, xGritOn, xToneOn, xChoOn, xPhaOn, xEchoOn, xHallOn, xPressOn, xWidthOn, xLimOn };

    inline const std::vector<ParamDef>& defs()
    {
        static const std::vector<ParamDef> all = []
        {
            std::vector<ParamDef> d;
            using K = ParamDef;
            auto add = [&] (std::string id, std::string name, K::Kind k, float lo, float hi, float def, std::string unit = "", std::vector<const char*> c = {})
            { d.push_back ({ std::move (id), std::move (name), std::move (unit), k, lo, hi, def, std::move (c) }); };
            auto pick = [&] (std::string id, std::string name, const std::vector<const char*>& c, int def) { add (std::move (id), std::move (name), K::choice, 0, (float) c.size() - 1, (float) def, "", c); };

            for (int i = 0; i < numOsc; ++i)
            {
                const std::string p = "o" + std::to_string (i + 1) + "_", n = "Osz " + std::to_string (i + 1) + " ";
                pick (p + "typ", n + "Bauart", engineNames(), i == 0 ? eTable : eOff);
                add (p + "quelle", n + "Quelle", K::integer, 0, 16, 0);
                add (p + "stellung", n + "Stellung", K::linear, 0, 1, i == 0 ? 0.66f : 0.0f, "%");
                add (p + "form", n + "Form", K::linear, 0, 1, 0, "%");
                add (p + "zusatz", n + "Zusatz", K::linear, 0, 1, 0, "%");
                add (p + "lauf", n + "Lauf", K::linear, 0, 2, 0, "x");
                add (p + "okt", n + "Oktave", K::integer, -4, 4, 0);
                add (p + "halb", n + "Halbton", K::integer, -12, 12, 0, "st");
                add (p + "fein", n + "Fein", K::linear, -100, 100, 0, "ct");
                add (p + "stimmen", n + "Stimmen", K::integer, 1, 8, 1);
                add (p + "verst", n + "Verstimmung", K::linear, 0, 1, 0.2f, "%");
                add (p + "breite", n + "Breite", K::linear, 0, 1, 0.6f, "%");
                add (p + "pegel", n + "Pegel", K::linear, 0, 1, 0.8f, "%");
                add (p + "pan", n + "Panorama", K::linear, -1, 1, 0, "pan");
                pick (p + "weg", n + "Weg", { "Filter 1", "Filter 2", "Beide", "Direkt" }, 0);
            }
            for (int i = 0; i < numFlt; ++i)
            {
                const std::string p = "f" + std::to_string (i + 1) + "_", n = "Filter " + std::to_string (i + 1) + " ";
                pick (p + "typ", n + "Bauart", filterNames(), i == 0 ? 1 : 3);
                add (p + "freq", n + "Frequenz", K::logarithmic, 20, 20000, i == 0 ? 20000.0f : 20.0f, "Hz");
                add (p + "reso", n + "Resonanz", K::linear, 0, 1, 0.1f, "%");
                add (p + "druck", n + "Übersteuerung", K::linear, 0, 30, 0, "dB");
                add (p + "key", n + "Tonfolge", K::linear, 0, 1, 0, "%");
                add (p + "huelle", n + "Hülle 2", K::linear, -1, 1, 0, "%");
                add (p + "mix", n + "Anteil", K::linear, 0, 1, i == 0 ? 1.0f : 0.0f, "%");
            }
            for (int i = 0; i < numEnv; ++i)
            {
                const std::string p = "h" + std::to_string (i + 1) + "_", n = "Hülle " + std::to_string (i + 1) + " ";
                add (p + "a", n + "Attack", K::cubic, 0.3f, 8000, 0.3f, "ms");
                add (p + "h", n + "Halten", K::cubic, 0, 4000, 0, "ms");
                add (p + "d", n + "Decay", K::cubic, 1, 15000, i == 0 ? 400.0f : 300.0f, "ms");
                add (p + "s", n + "Sustain", K::linear, 0, 1, i == 0 ? 0.8f : 0.0f, "%");
                add (p + "r", n + "Release", K::cubic, 1, 15000, 120, "ms");
                add (p + "k", n + "Krümmung", K::linear, 0, 1, 0.6f, "%");
            }
            for (int i = 0; i < numLfo; ++i)
            {
                const std::string p = "l" + std::to_string (i + 1) + "_", n = "LFO " + std::to_string (i + 1) + " ";
                pick (p + "form", n + "Form", lfoShapes(), 0);
                pick (p + "sync", n + "Takt", { "Frei", "Takt" }, 1);
                add (p + "hz", n + "Tempo", K::logarithmic, 0.02f, 40, 1, "Hz");
                pick (p + "takt", n + "Raster", divisionNames(), 8);
                pick (p + "modus", n + "Ablauf", { "Durchlaufend", "Neustart", "Einmal" }, 1);
                add (p + "phase", n + "Phase", K::linear, 0, 1, 0, "%");
            }
            for (int i = 0; i < numMacro; ++i) add ("m" + std::to_string (i + 1), "Makro " + std::to_string (i + 1), K::linear, 0, 1, 0, "%");
            for (int i = 0; i < numSlots; ++i)
            {
                const std::string p = "x" + std::to_string (i + 1) + "_", n = "Kabel " + std::to_string (i + 1) + " ";
                pick (p + "q", n + "Quelle", sourceNames(), 0);
                add (p + "z", n + "Ziel", K::integer, -1, (float) total - 1, -1);
                add (p + "b", n + "Betrag", K::linear, -1, 1, 0, "%");
            }
            add ("g_pegel", "Lautstärke", K::linear, -36, 12, -6, "dB");
            pick ("g_modus", "Spielweise", { "Mehrstimmig", "Mono", "Legato" }, 0);
            add ("g_glide", "Glide", K::cubic, 0, 2000, 0, "ms");
            add ("g_bend", "Pitchbend", K::integer, 0, 24, 2, "st");
            pick ("g_akkord", "Akkordspeicher", chordNames(), 0);
            add ("g_anschlag", "Anschlag auf Pegel", K::linear, 0, 1, 0.5f, "%");
            add ("g_toleranz", "Bauteiltoleranz", K::linear, 0, 1, 0.1f, "%");
            pick ("g_filterweg", "Filterweg", { "Hintereinander", "Nebeneinander" }, 0);
            add ("g_transp", "Transponieren", K::integer, -24, 24, 0, "st");
            add ("g_stimmung", "Stimmung", K::linear, -100, 100, 0, "ct");
            add ("g_fahrt", "Tonhöhenfahrt (Hülle 3)", K::linear, -48, 48, 0, "st");
            add ("g_aus", "Ausgang", K::linear, -36, 24, 0, "dB");

            pick ("v_an", "Verzerrer", { "Aus", "An" }, 0); pick ("v_typ", "Verzerrer Kennlinie", Distortion::names(), 0);
            add ("v_menge", "Verzerrer Menge", K::linear, 0, 1, 0.3f, "%"); add ("v_klang", "Verzerrer Klang", K::linear, 0, 1, 0.5f, "%"); add ("v_mix", "Verzerrer Anteil", K::linear, 0, 1, 1, "%");
            pick ("k_an", "Körnung", { "Aus", "An" }, 0); add ("k_rate", "Körnung Abtastrate", K::logarithmic, 1000, 44100, 22050, "Hz"); add ("k_bits", "Körnung Wortbreite", K::linear, 4, 16, 12, "bit"); add ("k_mix", "Körnung Anteil", K::linear, 0, 1, 1, "%");
            pick ("t_an", "Klang", { "Aus", "An" }, 0); add ("t_tief", "Klang Tiefen", K::linear, -15, 15, 0, "dB"); add ("t_freq", "Klang Mittenfrequenz", K::logarithmic, 150, 8000, 1000, "Hz"); add ("t_mitte", "Klang Mitten", K::linear, -15, 15, 0, "dB"); add ("t_hoch", "Klang Höhen", K::linear, -15, 15, 0, "dB");
            pick ("c_an", "Chorus", { "Aus", "An" }, 0); add ("c_rate", "Chorus Tempo", K::logarithmic, 0.05f, 8, 0.5f, "Hz"); add ("c_tiefe", "Chorus Tiefe", K::linear, 0, 1, 0.5f, "%"); add ("c_mix", "Chorus Anteil", K::linear, 0, 1, 0.6f, "%");
            pick ("p_an", "Phaser", { "Aus", "An" }, 0); add ("p_rate", "Phaser Tempo", K::logarithmic, 0.02f, 8, 0.2f, "Hz"); add ("p_tiefe", "Phaser Tiefe", K::linear, 0, 1, 0.6f, "%"); add ("p_rueck", "Phaser Rückweg", K::linear, 0, 1, 0.4f, "%"); add ("p_mix", "Phaser Anteil", K::linear, 0, 1, 0.8f, "%");
            pick ("e_an", "Echo", { "Aus", "An" }, 0); pick ("e_takt", "Echo Raster", divisionNames(), 10); add ("e_rueck", "Echo Rückweg", K::linear, 0, 1, 0.45f, "%"); add ("e_klang", "Echo Klang", K::linear, 0, 1, 0.5f, "%"); add ("e_kreuz", "Echo Kreuzung", K::linear, 0, 1, 0.5f, "%"); add ("e_mix", "Echo Anteil", K::linear, 0, 1, 0.3f, "%");
            pick ("r_an", "Hall", { "Aus", "An" }, 0); add ("r_zeit", "Hall Zeit", K::logarithmic, 0.2f, 20, 2.2f, "s"); add ("r_groesse", "Hall Größe", K::linear, 0, 1, 0.5f, "%"); add ("r_vor", "Hall Vorlauf", K::linear, 0, 250, 12, "ms"); add ("r_daempf", "Hall Dämpfung", K::linear, 0, 1, 0.45f, "%"); add ("r_tief", "Hall Tiefenschnitt", K::logarithmic, 20, 1000, 180, "Hz"); add ("r_mix", "Hall Anteil", K::linear, 0, 1, 0.3f, "%");
            pick ("d_an", "Presse", { "Aus", "An" }, 0); add ("d_menge", "Presse Menge", K::linear, 0, 1, 0.5f, "%"); add ("d_tempo", "Presse Tempo", K::linear, 0, 1, 0.5f, "%"); add ("d_mix", "Presse Anteil", K::linear, 0, 1, 1, "%");
            pick ("b_an", "Breite", { "Aus", "An" }, 0); add ("b_breite", "Breite Seiten", K::linear, 0, 2, 1, "x"); add ("b_mono", "Breite Mono unter", K::logarithmic, 20, 500, 120, "Hz");
            pick ("z_an", "Begrenzer", { "Aus", "An" }, 1); add ("z_druck", "Begrenzer Druck", K::linear, 0, 18, 0, "dB"); add ("z_decke", "Begrenzer Decke", K::linear, -12, 0, -0.5f, "dB");
            return d;
        }();
        return all;
    }

    inline int indexOf (const std::string& id)
    {
        const auto& d = defs();
        for (size_t i = 0; i < d.size(); ++i) if (d[i].id == id) return (int) i;
        return -1;
    }

    /** Namen der Quellen je Bauart (Wellentisch, Teiltonsatz, Saitenmodell, Textur). */
    inline const std::vector<const char*>& sourceList (int engine)
    {
        static const std::vector<const char*> none { "-" }, file { "Eigene Datei" }, noise { "Rauschen" };
        switch (engine) { case eTable: return tables::names(); case ePartials: return spectra::names(); case eString: return stringNames(); case eGrains: return textureNames(); case eSample: return file; case eNoise: return noise; default: return none; }
    }
} // namespace sy
} // namespace mr
