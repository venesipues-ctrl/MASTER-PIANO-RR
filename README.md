# MASTER PIANO R.R.

## Compilar e instalar
Sube todo (incluida `.github/workflows/build.yml`) a un repositorio de GitHub > Actions > descarga el artefacto.
Copia `MASTER-PIANO-RR.vst3` a `C:\Program Files\Common Files\VST3\`, escanea en FL Studio e insértalo en el canal de Mixer del piano.

## Controles
- Attack/Softness suaviza el golpe completo; Hammer solo los agudos del impacto.
- String: nivel de 12 resonadores afinados (simulación, no modelado físico). Sustain: cuánto duran.
- Warmth recorta agudos; Body realza 230 Hz; Brightness (5 = neutro).
- Decay (5 = neutro) alarga o acorta la caída; Natural Release suaviza el final.
- Room une tamaño, tiempo y mezcla de la sala. Stereo Depth (5 = neutro).
- Mix, Output, Power, Bypass. Perillas: arrastrar.
- Tus ajustes se guardan con el proyecto; para un preset propio usa "Save preset as" del menú del plugin en FL.

## Pruebas
Hechas (solo DSP, `g++ -std=c++17 tests/test.cpp`): 44.1/48/96 kHz, salida finita y sin pasar de 1.0 con todo al máximo,
los controles cambian la señal (salvo Mix y Width, sin comprobación numérica) y Softness reduce el ataque.
Pendientes: compilación con JUCE, FL Studio, sonido a oído, CPU, automatización, guardado, redimensionado, mono.
