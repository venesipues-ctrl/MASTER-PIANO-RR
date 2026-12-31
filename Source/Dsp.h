#pragma once
// DSP sin dependencias. Orden: ataque > tono > cola > resonancia > sala > estéreo > mezcla > salida.
// El ataque va primero para medir el golpe original; la sala va al final para no alimentar la resonancia.
#include <algorithm>
#include <cmath>
#include <vector>
enum { SOFT, HAMMER, STRING, SUSTAIN, WARMTH, BODY, BRIGHT, DECAY, RELEASE, ROOM, WIDTH, MIX, OUTPUT, NP };

struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] = {}, z2[2] = {};
    float run (float x, int c) { float y = b0*x + z1[c]; z1[c] = b1*x - a1*y + z2[c]; z2[c] = b2*x - a2*y; return y; }
    // type 0 pasa-bajos, 1 campana, 2 estante agudo (RBJ)
    void set (int type, float f, float q, float db, float sr) {
        float w = 6.2831853f * std::min (f, sr*0.45f) / sr, cs = std::cos (w), al = std::sin (w)/(2*q), A = std::pow (10.f, db/40), a0;
        if (type == 0)      { b0 = (1-cs)/2; b1 = 1-cs; b2 = b0; a0 = 1+al; a1 = -2*cs; a2 = 1-al; }
        else if (type == 1) { b0 = 1+al*A; b1 = -2*cs; b2 = 1-al*A; a0 = 1+al/A; a1 = -2*cs; a2 = 1-al/A; }
        else { float s = 2*std::sqrt (A)*al;
            b0 = A*((A+1)+(A-1)*cs+s); b1 = -2*A*((A-1)+(A+1)*cs); b2 = A*((A+1)+(A-1)*cs-s);
            a0 = (A+1)-(A-1)*cs+s; a1 = 2*((A-1)-(A+1)*cs); a2 = (A+1)-(A-1)*cs-s; }
        b0/=a0; b1/=a0; b2/=a0; a1/=a0; a2/=a0;
    }
};
struct Line {   // retardo con realimentación amortiguada
    std::vector<float> d; size_t i = 0; float lp = 0;
    void size (float n) { d.assign ((size_t) std::max (1.f, n), 0.f); i = 0; lp = 0; }
    float comb (float x, float fb, float damp) { float y = d[i]; lp = y*(1-damp) + lp*damp; d[i] = x + lp*fb; if (++i == d.size()) i = 0; return y; }
    float allpass (float x) { float y = d[i]; d[i] = x + y*0.5f; if (++i == d.size()) i = 0; return y - x; }
};
struct PianoDsp {
    float sr = 44100, target[NP] = {}, p[NP] = {}, fast = 0, slow = 0, env = 0, peak = 0, tail = 1, hfLp[2] = {};
    float transient = 0, resonance = 0;      // para los medidores
    int tick = 0;
    Biquad warm, body, bright;
    Line string[12], room[2][4], diff[2][2], rel[2];

    void prepare (double rate) {
        sr = (float) rate;
        for (int n = 0; n < 12; ++n) string[n].size (sr / (130.81f * std::pow (2.f, n/12.f)));
        const float t[4] = { .0297f, .0371f, .0411f, .0437f };
        for (int c = 0; c < 2; ++c) {
            for (int n = 0; n < 4; ++n) room[c][n].size (sr*(t[n] + c*.0007f));
            diff[c][0].size (sr*(.005f + c*.0003f)); diff[c][1].size (sr*(.0017f + c*.0002f));
            rel[c].size (sr*(.067f + c*.011f));
        }
        fast = slow = env = peak = 0; tail = 1; tick = 0; hfLp[0] = hfLp[1] = 0;
        for (auto* b : { &warm, &body, &bright }) for (int c = 0; c < 2; ++c) b->z1[c] = b->z2[c] = 0;
        std::copy (target, target+NP, p);
    }
    float coef (float seconds) const { return 1 - std::exp (-1/(seconds*sr)); }
    void follow (float& e, float x, float up, float down) { e += (x-e) * coef (x > e ? up : down); }

    void process (float& L, float& R) {
        for (int n = 0; n < NP; ++n) p[n] += (target[n]-p[n]) * 0.002f;
        if (tick++ % 32 == 0) {
            warm.set (0, 16000*std::pow (0.09f, p[WARMTH]/10), 0.6f, 0, sr);
            body.set (1, 230, 0.7f, p[BODY]*0.5f, sr);
            bright.set (2, 3200, 0.7f, (p[BRIGHT]-5)*1.4f, sr);
        }
        float in[2] = { L, R }, x[2];
        const float level = std::max (std::fabs (L), std::fabs (R));
        // Transitorios
        follow (fast, level, .0005f, .03f); follow (slow, level, .03f, .12f);
        const float t = std::min (2.f, std::max (0.f, fast/(slow+1e-5f) - 1));
        const float gSoft = 1/(1 + t*p[SOFT]*0.12f), gHam = 1/(1 + t*p[HAMMER]*0.4f);
        transient = 1 - gSoft*gHam;
        for (int c = 0; c < 2; ++c) {
            hfLp[c] += (in[c]-hfLp[c]) * std::min (1.f, 6.2831853f*1200/sr);   // martillo: solo agudos
            x[c] = (hfLp[c] + (in[c]-hfLp[c])*gHam) * gSoft;
            x[c] = bright.run (body.run (warm.run (x[c], c), c), c);
        }
        // Cola: DECAY cambia la caída; NATURAL RELEASE añade un final suave cuando la señal cae
        follow (env, level, .005f, .08f); follow (peak, level, .005f, 1.5f);
        const float ratio = std::max (0.08f, std::min (1.f, env/(peak+1e-5f)));
        const float gate = std::min (1.f, env*300);                    // no subir el ruido de fondo
        tail += (std::pow (ratio, (5-p[DECAY])*0.09f*gate) - tail) * coef (.03f);
        const float falling = 1-ratio;
        for (int c = 0; c < 2; ++c) {
            x[c] *= tail;
            x[c] += rel[c].comb (x[c], 0.55f, 0.6f) * falling * p[RELEASE]*0.05f;
        }
        // Resonancia simpática: 12 cuerdas afinadas (C3-B3)
        const float fbT = 0.3f + p[SUSTAIN]*0.19f;                       // segundos
        const float excite = (x[0]+x[1]) * 0.5f * (1 - std::min (1.f, t));
        float res = 0;
        for (int n = 0; n < 12; ++n) {
            const float fb = std::pow (0.001f, (float) string[n].d.size()/(sr*fbT));
            res += string[n].comb (excite*(1-fb), fb, 0.25f);
        }
        res *= p[STRING]*0.09f;
        resonance = std::fabs (res);
        // Sala (una perilla: tamaño, tiempo y mezcla) y profundidad estéreo
        const float size = p[ROOM]/10, mono = (x[0]+x[1])*0.5f + res;
        float wet[2];
        for (int c = 0; c < 2; ++c) {
            float s = 0;
            for (auto& line : room[c]) s += line.comb (mono*0.25f, 0.6f + 0.25f*size, 0.3f + p[WARMTH]*0.04f);
            wet[c] = diff[c][1].allpass (diff[c][0].allpass (s)) * size*0.6f;
            x[c] += res + wet[c];
        }
        const float mid = (x[0]+x[1])*0.5f, side = (x[0]-x[1])*0.5f * p[WIDTH]/5;
        x[0] = mid+side; x[1] = mid-side;
        const float gain = std::pow (10.f, p[OUTPUT]/20), mix = p[MIX]/10;
        for (int c = 0; c < 2; ++c) {
            float y = (in[c] + (x[c]-in[c])*mix) * gain;
            if (std::fabs (y) > 0.9f) y = std::copysign (0.9f + 0.1f*std::tanh ((std::fabs (y)-0.9f)*10), y);
            (c ? R : L) = y;
        }
    }
};
