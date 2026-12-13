# OSCILLO-GRAIN // Granular Texture Delay & Analog Color (VST3 / AU / Standalone)

Proyecto nativo completo en **C++17 / JUCE 8 / CMake** con los 8 módulos DSP de estudio, interfaz skeuomórfica 3D sobre mesa de estudio reactiva a 60 FPS, osciloscopio CRT con XY Pad, Mini CRT FFT de 5 bandas, medidor VU analógico y los **50 presets de fábrica**.

---

## Opción 1 (La más rápida — SIN instalar nada en tu PC): Compilar `.vst3` en GitHub gratis en 5 minutos

1. Crea una cuenta o entra en [GitHub](https://github.com) y crea un repositorio nuevo (puede ser privado).
2. Sube todo el contenido de esta carpeta (incluyendo `.github/workflows/build.yml`).
3. Ve a la pestaña **Actions** del repositorio -> selecciona **Build OSCILLO-GRAIN VST3 & AU**.
4. Cuando termine (unos 4–6 minutos), descarga el archivo **`OSCILLO-GRAIN-Windows-VST3`** (o **`OSCILLO-GRAIN-macOS-VST3-AU`**).
5. Copia **`OSCILLO-GRAIN.vst3`** en:
   - **Windows:** `C:\Program Files\Common Files\VST3\`
   - **macOS:** `~/Library/Audio/Plug-Ins/VST3/` (y `.component` en `~/Library/Audio/Plug-Ins/Components/`)
6. Escanea plugins en FL Studio / Ableton Live / Logic / Cubase y listo.

---

## Opción 2: Compilar localmente en Windows (1 clic)

Requisitos gratuitos:
- [Visual Studio 2022 Community](https://visualstudio.microsoft.com/) (marca la carga **"Desarrollo para el escritorio con C++"**)
- [CMake](https://cmake.org/download/) (marca "Add CMake to system PATH")
- [Git](https://git-scm.com/)

Luego solo haz doble clic en **`build_windows.bat`**. CMake descargará JUCE 8.0.4 automáticamente y compilará:
`build\OscilloGrain_artefacts\Release\VST3\OSCILLO-GRAIN.vst3`

---

## Arquitectura DSP incluida (65 parámetros automatizables)
1. **Half-Time + Tape Stop:** Sincronizado al BPM del DAW (`1/2`, `1/4`, `1/8`, `1/16`), velocidades `1.5x / 2x / 4x`, `Smooth`, filtro `Band`, `Mix`, y freno de cinta `Tape Stop` (`1/4 | 1/2 | 1B`) con interpolación cúbica Hermite.
2. **Delay & Granular:** Motor estéreo de hasta 48 granos simultáneos con 5 algoritmos (`MELODÍAS`, `VOCES`, `TEXTURAS`, `RÍTMICO`, `AMBIENTE`), `Sync` (`1/16`, `1/8`, `1/4`, `1/8D`), `Reversa`, `Grano`, `Densidad` compensada, `Spray`, `Feedback` (0–120% con soft-clipper, amortiguación >12 kHz y DC blocker), `Freeze` infinito y `Chop` rítmico.
3. **Color & Textura:** Saturador asimétrico 2x OS, Distorsión grit, Bitcrush combinado, 4 texturas Foley procedurales (`VINYL`, `TAPE`, `RAIN`, `STATIC`) con `FOLLOW`, `Color/Timbre` y selector `FX ORDER: PRE / POST`.
4. **Modulación & Pitch:** Transposición `-24` a `+24 st`, `CHORD` (6 modos), `Mod Pitch`, `VINTAGE MOD`, `LFO / ENV` -> `PITCH / GRANO / FILTRO`.
5. **Analog Chorus (BBD):** Emulación estéreo estilo Juno con True Bypass al 0%.
6. **Reverb Espacial:** Reverb FDN Hadamard modulada + modo `REVERSE` real.
7. **EQ 5 Bandas + Mini CRT FFT 60 FPS + Dinámica:** 5 filtros Biquad RBJ (`HPF`, `LOW`, `MID + Q`, `HIGH`, `LPF`), `Ducking`, `Width` con mono sub-100Hz, `SIDE ONLY`, `Dry/Wet` equal-power, `Output` y limitador transparente en `-0.3 dBFS`.
8. **Analog Comp + VU Meter:** Modos `OPTO (2A)` y `FET (76)`, `SC HPF` 100 Hz, compresión paralela y aguja VU balística (`GR / OUT`).
