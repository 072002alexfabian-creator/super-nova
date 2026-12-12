# BAGGI (VST3, Mac y Windows)

Instalar: copia `BAGGI.vst3` a `C:\Program Files\Common Files\VST3\` (Windows)
o `/Library/Audio/Plug-Ins/VST3/` (Mac) y vuelve a escanear.

- **Drive, Softness, Hard/Soft/Round**: cuánto y cómo recorta.
- **Clip**: punto de recorte. **Ceiling**: máximo de salida. **Link**: los une.
- **Drum Mode**: Transient, Sustain, Attack, Release, Sensitivity y Mix.
- **Calidad**: Zero Latency (por defecto, sin retraso), Auto HQ y hasta 16x (con latencia).
- **Match, Delta, Bypass, Stereo Link, Reset Max**.
- **Strict**: encendido respeta el Ceiling; apagado reduce el aliasing pero permite picos por encima.
- **Temas**: Tricolor, Lavanda, Amarillo, Plomo, Salvia, Coral, Perla.

Con Output por encima de 0 dB la salida puede pasar el Ceiling. El True Peak es una estimación.
Usa JUCE 8 (AGPLv3 o licencia comercial: https://juce.com/get-juce).
