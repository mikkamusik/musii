    // Teil von SynthEngine: Obertöne und Saiten auf der Teiltonbank

    void renderPartials (Voice& v, OscState& o, const Source& src, double hz, double pos, double form, double extra, double spread, double move, int uni, double detune, float* L, float* R, int n)
    {
        if (src.model == nullptr || src.model->frames == 0) return;
        const auto& m = *src.model;
        const int per = std::max (1, std::min ({ m.partials, PartialBank::maxPartials / uni, (int) (0.47 * fs / hz) + 1 }));
        const bool first = o.fresh;
        if (first) { o.bank.clear(); o.frame = 0; o.slow = 0; o.lastW = -1; o.lastTilt = -99; }
        if (o.slow <= 0 || per * uni > o.partials)
        {
            o.partials = per * uni; o.bank.setCount (o.partials);
            if (first) for (int k = 0; k < o.partials; ++k) o.bank.setPhase (k, uni > 1 || spread > 0.01 ? (float) (v.rng.uni() * kTwoPi) : 0.0f);
            // Form kippt das Spektrum: 0.5 neutral, 0 dunkel, 1 hell. Bei 0 (Grundstellung) bleibt das Original unverändert.
            const float tilt = form < 0.001 ? 0.0f : (float) ((form - 0.5) * 3.0);
            if (std::abs (tilt - o.lastTilt) > 0.004f) { o.lastTilt = tilt; for (int k = 0; k < (int) o.tilt.size(); ++k) o.tilt[(size_t) k] = std::pow ((float) (k + 1), tilt); }
            const double frame = pos * (m.frames - 1) + o.frame, B = extra * extra * 0.012;
            double raw = 1e-9, tilted = 1e-9;
            for (int k = 0; k < per; ++k) { const float a = m.ampAt (frame, k); o.level[(size_t) k] = a * o.tilt[(size_t) k]; raw += (double) a * a; tilted += (double) o.level[(size_t) k] * o.level[(size_t) k]; }
            const float g = (float) (0.55 * std::sqrt (raw / tilted) / std::sqrt ((double) uni) * modelGain (m)), w0 = (float) (kTwoPi * hz / fs);
            for (int u = 0; u < uni; ++u)
            {
                const float w = w0 * (float) std::exp2 ((uni < 2 ? 0.0 : (2.0 * u / (uni - 1) - 1.0) * detune * detune * 0.7) / 12.0);
                for (int k = 0; k < per; ++k)
                {
                    const int q = u * per + k; const double h = k + 1;
                    o.bank.setFrequency (q, (float) (w * h * m.ratioAt (frame, k) * (B > 0 ? std::sqrt ((1 + B * h * h) / (1 + B)) : 1.0)));
                    const float pn = (float) (spread * 0.85) * (k == 0 && uni < 2 ? 0.0f : ((k + u) & 1) ? 1.0f : -1.0f), a = o.level[(size_t) k] * g;
                    o.bank.setTarget (q, a * std::sqrt (1.0f - pn), a * std::sqrt (1.0f + pn));
                }
            }
            if (first) { o.bank.snap(); o.fresh = false; }
            o.bank.beginRamp (slowRate); o.slow = slowRate;
            o.frame += move * slowRate / fs * m.frameRate;
        }
        o.bank.render (L, R, n); o.slow -= n;
    }

    static double modelGain (const PartialModel& m)
    {
        // Lautheit der lautesten Stelle auf einen festen Wert bringen
        static thread_local const PartialModel* last = nullptr; static thread_local double gain = 1.0;
        if (last == &m) return gain;
        double best = 1e-9;
        for (int f = 0; f < m.frames; f += std::max (1, m.frames / 64)) { double e = 0; for (int k = 0; k < m.partials; ++k) { const double a = m.amp[(size_t) (f * m.partials + k)]; e += a * a; } best = std::max (best, e); }
        last = &m; return gain = 1.0 / std::sqrt (best);
    }

    /** Angeschlagene Körper: jede Eigenschwingung klingt für sich aus. Zwei leicht verstimmte Saiten geben Schwebung und Nachklang. */
    void renderString (Voice& v, OscState& o, int model, double hz, double hard, double stiff, double damp, double spread, double detune, float* L, float* R, int n)
    {
        struct Body { double strike, bright, stiffness, t60, hfLoss, beat, knock, fastPart; std::vector<double> ratios; std::vector<double> levels; double gain = 1.0; };
        static const std::vector<Body> bodies
        {
            { 0.118, 1.0, 1.0,  9.0, 0.55, 0.9, 0.55, 0.62, {}, {} },
            { 0.105, 2.6, 1.3,  4.2, 0.42, 4.5, 0.80, 0.70, {}, {}, 1.6 },
            { 0.0,   1.0, 0.0,  5.5, 1.30, 0.6, 0.25, 0.30, { 1, 2, 3, 4, 6.27, 7.11, 17.5, 20.3 }, { 1, .32, .16, .05, .10, .22, .10, .06 } },
            { 0.205, 2.0, 0.5,  3.4, 0.70, 1.2, 0.12, 0.40, {}, {}, 1.25 },
            { 0.0,   1.0, 0.0,  0.9, 2.20, 0.0, 0.70, 0.20, { 1, 3.93, 9.24, 16.2 }, { 1, .35, .16, .06 }, 1.7 },
            { 0.0,   1.0, 0.0, 11.0, 0.90, 0.5, 0.20, 0.25, { 0.5, 1, 1.189, 1.5, 2, 2.514, 2.662, 3.011, 4.166, 5.433, 6.796, 8.215 }, { .55, .8, .62, .42, 1, .38, .33, .24, .28, .2, .13, .09 } },
        };
        const Body& b = bodies[(size_t) clamp (model, 0, (int) bodies.size() - 1)];
        const bool modal = ! b.ratios.empty();
        const int per = modal ? (int) b.ratios.size() : std::max (1, std::min (96, (int) (0.46 * fs / hz)));

        if (o.fresh)
        {
            o.fresh = false; o.bank.clear(); o.partials = per * 2; o.bank.setCount (o.partials); o.slow = 0; o.lastW = -1;
            const double velocity = 0.25 + 0.75 * v.vel, note = 69 + 12 * std::log2 (hz / 440.0);
            const double corner = 260.0 * std::pow (28.0, clamp (0.15 + 0.62 * hard + 0.30 * velocity, 0.0, 1.0)) * b.bright;
            const double t0 = b.t60 * std::exp2 (-(note - 45) / 22.0) * std::pow (0.04, damp);
            double energy = 1e-9;
            for (int k = 0; k < per; ++k)
            {
                const double h = modal ? b.ratios[(size_t) k] : k + 1, f = hz * h;
                double a = modal ? b.levels[(size_t) k] * std::pow (h, (hard - 0.4) * 0.9) : std::abs (std::sin (kPi * h * b.strike)) / std::pow (h, 0.75);
                a /= 1.0 + std::pow (f / corner, 2.0);
                // Resonanzkörper: Tiefen fallen unter 90 Hz ab, leichte Präsenz um 2.4 kHz
                a *= std::sqrt (f / (f + 60.0)) * (1.0 + 0.5 * std::exp (-0.5 * std::pow (std::log2 (f / 2400.0) / 0.6, 2)));
                energy += a * a;
                const double t60 = std::max (0.03, t0 / (1.0 + b.hfLoss * std::pow (f / 1000.0, 1.15)));
                o.level[(size_t) k] = (float) (a * b.fastPart); o.level[(size_t) (per + k)] = (float) (a * (1.0 - b.fastPart));
                o.decay[(size_t) k] = (float) std::pow (10.0, -3.0 * slowRate / (fs * t60 * 0.38)); o.decay[(size_t) (per + k)] = (float) std::pow (10.0, -3.0 * slowRate / (fs * t60 * 1.25));
                const float ph = (float) (v.rng.uni() * 0.5); o.bank.setPhase (k, ph); o.bank.setPhase (per + k, ph + 0.3f);
            }
            const float g = (float) (0.62 * b.gain / std::sqrt (energy)); for (int k = 0; k < 2 * per; ++k) o.level[(size_t) k] *= g;
            o.knock = (float) (b.knock * 0.32 * (0.3 + 0.7 * hard) * velocity); o.knockBp.reset(); o.knockBp.set (clamp (hz * 2.7, 180.0, 1500.0), 0.9, fs);
        }
        if (o.slow <= 0)
        {
            const int count = o.partials / 2; const float w0 = (float) (kTwoPi * hz / fs), key = w0 + (float) stiff;
            const bool retune = std::abs (key - o.lastW) > 1e-7f;
            if (retune)
            {
                o.lastW = key; const double B = modal ? 0.0 : b.stiffness * (0.00022 + 0.02 * stiff * stiff) * std::exp2 ((69 + 12 * std::log2 (hz / 440.0) - 48) / 14.0), beat = std::exp2 ((b.beat * (0.35 + detune * 2.0)) / 1200.0);
                for (int k = 0; k < count; ++k)
                {
                    const double h = modal ? 1.0 + (b.ratios[(size_t) std::min (k, (int) b.ratios.size() - 1)] - 1.0) * (1.0 + stiff * 0.5) : (k + 1) * std::sqrt ((1 + B * (k + 1.0) * (k + 1.0)) / (1 + B));
                    o.bank.setFrequency (k, (float) (w0 * h / beat)); o.bank.setFrequency (count + k, (float) (w0 * h * beat));
                }
            }
            const float rel = v.held ? 1.0f : (float) std::pow (10.0, -3.0 * slowRate / (fs * 0.28));
            for (int k = 0; k < o.partials; ++k)
            {
                o.level[(size_t) k] *= rel; const float a = o.level[(size_t) k], pn = (float) (spread * 0.6) * (k < count ? -1.0f : 1.0f) * ((k & 1) ? 1.0f : 0.5f);
                o.bank.setTarget (k, a * std::sqrt (1 - pn), a * std::sqrt (1 + pn)); o.level[(size_t) k] *= o.decay[(size_t) k];
            }
            o.bank.beginRamp (slowRate); o.slow = slowRate;
        }
        o.bank.render (L, R, n); o.slow -= n;
        if (o.knock > 1e-4f)
        {   // Hammergeräusch
            const float de = (float) std::exp (-1.0 / (0.007 * fs));
            for (int k = 0; k < n; ++k) { o.knockBp.tick (v.rng.bi()); const float x = (float) o.knockBp.bp * o.knock; L[k] += x; R[k] += x; o.knock *= de; }
        }
    }
