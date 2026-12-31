#pragma once

// A dry source at the bell. Supply a separate state for each installation.
// Frequencies and drive types follow the maker examples in README.md.
// Response times, spectral weights and fluctuations are listening estimates.
namespace horns {
constexpr int rate = 48000;
enum Drive { Electric, Gas, Compressor, Air, Piston };

struct Profile {
    Drive drive;
    int low, high, attack, release;
    float second, third, edge, bell, bend, gain;
    unsigned seed;
};

inline float smooth(float x) {
    return x <= 0 ? 0 : x >= 1 ? 1 : x*x*(3-2*x);
}

// Turns to sine, with the argument reduced to a quarter wave.
inline float sine(float x) {
    x -= __builtin_floorf(x + .5f);
    if (x > .25f) x = .5f-x;
    if (x < -.25f) x = -.5f-x;
    x *= 6.283185307f;
    float z = x*x;
    return x*(1-z*(1.f/6-z*(1.f/120-z*(1.f/5040-z/362880))));
}

// Damped bandpass. The bell rings at its own frequencies as the drive starts or stops.
struct Mode {
    float a = 0, b = 0, gain = 0, z1 = 0, z2 = 0;
    void tune(float hz, float q) {
        float alpha = sine(hz/rate)/(2*q);
        a = 2*sine(.25f+hz/rate)/(1+alpha);
        b = (1-alpha)/(1+alpha);
        gain = alpha/(1+alpha);
    }
    float tick(float x) {
        float y = gain*x+z1;
        z1 = a*y+z2;
        z2 = -gain*x-b*y;
        return y;
    }
};

struct Bell {
    double phase = 0;
    float hz = 0, amplitude = 0, flutter = 0, ripple = 0;
    Mode fundamental, second, third, flare, throat, rim;

    void tune(int frequency, const Profile& p) {
        hz = float(frequency);
        // A damped mode falls to 1/e in Q/(pi*f) seconds. Estimate the
        // fundamental's decay from this installation's release budget.
        // The higher modes die sooner, leaving the bell at its own pitch.
        float decay = .001f*p.release / (p.drive == Electric ? 4.1f : 4.6f);
        float q = 3.14159265f*hz*decay;
        fundamental.tune(hz, q);
        second.tune(2*hz, 1.16f*q);
        third.tune(3*hz, .92f*q);
        flare.tune(p.bell, 2.9f);
        throat.tune(1.86f*p.bell, 1.35f);
        rim.tune(2.48f*p.bell, 4.7f);
    }

    // Approximate the pressure pulse of a diaphragm lifting off its seat.
    // For an open fraction w the differentiated rectangular pulse has
    // coefficients proportional to sin(n*pi*w). The first three orders
    // are voiced separately. Round the edges by tapering the rest.
    static float pulse(float s, float c, float width) {
        float aperture = sine(.25f + .5f*width);
        float last = 0, order = s, prev = 0, weight = 1;
        float y = 0;
        constexpr float rolloff[] = {0, 0, 0, .48f, .34f, .23f, .15f, .09f, .04f};
        for (float level : rolloff) {
            y += level*weight*order;
            float next = 2*c*order-last;
            last = order;
            order = next;
            next = 2*aperture*weight-prev;
            prev = weight;
            weight = next;
        }
        return y;
    }

    float tick(const Profile& p, float drive, float air, float jitter, float noise, bool upper) {
        const bool piston = p.drive == Piston;
        const bool electric = p.drive == Electric;
        // Two diaphragms on a common supply can start and stop separately.
        float threshold = electric ? .035f : .19f;
        float open = smooth((drive-threshold-(upper ? .085f : 0))/.36f);
        float force = piston ? drive*drive*smooth((drive-.78f)/.22f) : open*(.26f+.74f*drive);
        amplitude += (force-amplitude) * ((upper ? 1.5f : 1.05f)*hz/rate);
        flutter += .00082f*(jitter-flutter);
        ripple += .024f*(noise-ripple);
        // Keep the maker's nominal frequency at full drive. Reduce pitch
        // sag on release as the diaphragm falls out of oscillation.
        float speed = piston ? drive : 1-p.bend*(1-drive)*(.5f+.5f*drive);
        phase += hz * double(speed) / rate;
        if (phase >= 1) phase -= 1;
        float motion = p.drive == Gas ? 1.65f : electric ? .87f : piston ? .45f : 1.15f;
        float turn = float(phase) + motion*(.59f*flutter+.012f*ripple);
        float s = sine(turn), c = sine(turn+.25f);
        float h2 = 2*s*c, h3 = 2*c*h2-s;
        float bright = drive*(1+motion*(1.9f*flutter+.32f*ripple));
        float texture;
        if (electric) {
            // The armature strikes the diaphragm once per period. A rounded
            // contact excites the metalwork even on a very short press.
            float contact = smooth((c-.78f-.04f*bright)/.20f);
            texture = contact*(1.33f+.8f*ripple);
        } else if (piston) {
            // Continuous crank motion, with no vent pulse or valve impact.
            // Compression and return occupy different parts of the cycle.
            float h4 = 2*h2*(c*c-s*s);
            texture = .38f*h4 - .14f*(2*c*h4-h3);
            h2 = .88f*h2 + .46f*(c*c-s*s);
        } else {
            // The opening changes with pressure and differs between bells.
            float width = (p.drive == Gas ? .175f : .22f) + .14f*p.edge
                        + .055f*(1-drive) + .31f*flutter + (upper ? .025f : 0);
            texture = pulse(s, c, width);
        }
        // Keep the second and third harmonics audible on small speakers
        // when the ship's fundamental is down at 90 or 110 Hz.
        float even = p.second*(.72f+.28f*bright)*h2;
        float odd = -p.third*bright*h3;
        float core = amplitude*(s+even+odd);
        float edge = amplitude*bright*p.edge*texture;
        float flow = throat.tick(air*noise*(.86f+.48f*s));
        float body = fundamental.tick(amplitude*s+.30f*flow);
        float ring = second.tick(amplitude*even+.32f*flow);
        float reed = third.tick(amplitude*odd+.19f*flow);
        float brass = flare.tick(edge+.21f*core+.58f*flow);
        float lip = rim.tick(edge+.49f*flow);
        // The bell keeps ringing at its fixed modes while the piston slows.
        float resonance = piston ? .75f : .57f;
        return (1-resonance)*core + resonance*(1.09f*body+.90f*ring+.78f*reed)
             + (electric ? 0 : .46f*edge) + .66f*brass + .68f*lip + .74f*flow;
    }
};

struct Voice {
    Profile profile;
    unsigned seed;
    Bell low, high;
    Mode valve, motor;
    int elapsed = 0;
    bool held = false, fresh = true;
    int stage = 0; // Silent, attack, sustain, release
    float supply = 0, drive = 0, click = 0, surge = 0;
    double rotor = 0;

    explicit Voice(const Profile& p) : profile(p), seed(p.seed) {
        low.tune(p.low, p);
        if (p.high) high.tune(p.high, p);
        valve.tune(p.bell*1.25f, 4);
        motor.tune(p.low*.67f, 2.4f);
    }
    float random() {
        seed = 1664525u*seed + 1013904223u;
        return float(seed >> 8)/8388608.f-1;
    }

    float tick(bool pressed) {
        const Profile& p = profile;
        const bool electric = p.drive == Electric, piston = p.drive == Piston;
        if (held != pressed) {
            held = pressed;
            elapsed = 0;
            stage = held ? 1 : 3;
            click = piston ? 0 : held ? .72f : .39f;
        }
        if (!stage) return 0;
        const int frames = 48*(held ? p.attack : p.release);
        if (elapsed < frames) ++elapsed;
        if (elapsed == frames) {
            if (!held) {
                unsigned next = seed;
                *this = Voice(p);
                seed = next;
                return 0;
            }
            stage = 2;
        }

        // Reopening retains pressure, motor speed and the ringing in both bells.
        float target = held ? 1 : 0;
        if (piston) {
            // Flywheel acceleration and coast. The piston excites the bell
            // most strongly near rated speed. No air valve or compressor.
            supply += (held ? 1.02f : -2.05f)/frames;
            supply = supply < 0 ? 0 : supply > 1 ? 1 : supply;
            drive = smooth(supply);
        } else if (p.drive == Compressor) {
            supply += (target-supply)*(held ? 8.f : 8.5f)/frames;
            drive += (supply-drive)*(held ? 7.f : 6.f)/frames;
        } else if (electric) {
            drive += (target-drive)*(held ? 6.f : 6.8f)/frames;
        } else {
            // Pressure behind a gas or ship whistle valve. The bell begins
            // to sound partway through filling and rings after the valve seats.
            float closing = p.drive == Gas ? 1.86f : 1.68f;
            supply += (held ? 1.3f : -closing)/frames;
            supply = supply < 0 ? 0 : supply > 1 ? 1 : supply;
            drive = smooth(supply);
        }
        if (held && drive > .9999f) drive = 1;
        float turbulence = random();
        surge += .00016f*(turbulence-surge);
        float air = electric ? .036f : piston ? 0 : .18f+.41f*(1-drive);
        air *= drive*(1+3.4f*surge);
        float signal = low.tick(p, drive, air, random(), turbulence, false);
        if (p.high) {
            float jet = random();
            signal += .89f*high.tick(p, drive, air, random(), jet, true);
        }
        float hardware = valve.tick(click*random());
        click *= .993f;
        if (p.drive == Compressor || piston) {
            rotor += (piston ? .5*p.low*drive : 157*supply)/rate;
            if (rotor >= 1) rotor -= 1;
            hardware += motor.tick(drive*(.081f*sine(float(rotor))+.38f*turbulence));
        }
        float y = p.gain*((1+3.1f*surge)*signal+hardware);
        // Keep the contact transient inside a short ramp on the first press.
        // On retrigger an existing resonance must never be gated.
        if (held && elapsed < 96 && fresh) y *= smooth((elapsed-1)/94.f);
        else fresh = false;
        if (!held) y *= smooth((frames-elapsed)/(.24f*frames));
        return y / __builtin_sqrtf(1+.82f*y*y);
    }
};
} // namespace horns
