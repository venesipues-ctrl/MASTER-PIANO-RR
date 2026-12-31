#include "../Source/Dsp.h"
#include <cassert>
#include <cstdio>
// devuelve {pico, energía del ataque, energía total} con dos acordes de prueba
static void run (float sr, const float (&v)[NP], double out[3]) {
    PianoDsp d; std::copy (v, v+NP, d.target); d.prepare (sr);
    out[0] = out[1] = out[2] = 0;
    for (int i = 0; i < (int) sr*4; ++i) {
        float t = std::fmod (i/sr, 2.f), e = std::exp (-2*t);
        float x = 0.25f*e*(std::sin (1382.f*t) + std::sin (1741.f*t) + std::sin (2070.f*t)), L = x, R = x;
        d.process (L, R);
        assert (std::isfinite (L) && std::isfinite (R));
        out[0] = std::max (out[0], (double) std::max (std::fabs (L), std::fabs (R)));
        if (t < 0.01f) out[1] += L*L;
        out[2] += L*L;
    }
}
int main() {
    const float flat[NP] = { 0,0,3,0,0,0,5,5,0,0,5,10,0 };
    for (float sr : { 44100.f, 48000.f, 96000.f }) {
        double base[3], r[3];
        run (sr, flat, base);
        for (int k = 0; k < NP; ++k) {                       // cada control cambia el audio
            float v[NP]; std::copy (flat, flat+NP, v);
            v[k] = k == MIX ? 0.f : k == OUTPUT ? -6.f : 10.f;
            if (k == MIX) v[WARMTH] = 10;
            if (k == WIDTH) v[ROOM] = 8;                      // entrada mono: el ancho sale de la sala
            run (sr, v, r);
            if (k != MIX && k != WIDTH) assert (std::fabs (r[2]-base[2]) > base[2]*1e-4);
            if (k == SOFT) assert (r[1] < base[1]);
        }
        float max[NP] = { 10,10,10,10,10,10,10,10,10,10,10,10,12 };
        run (sr, max, r); assert (r[0] <= 1.0);
        printf ("%.0f Hz OK, pico al máximo %.3f\n", sr, r[0]);
    }
}
