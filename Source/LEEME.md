# SUPER NOVA (VST3, Mac y Windows)

## 1. Compilar gratis con GitHub
1. Descomprime este zip en tu computadora.
2. En github.com pulsa **New**, nombra el repositorio `SuperNova` y créalo.
3. Sube el proyecto. Lo más fácil es con **GitHub Desktop** (desktop.github.com):
   File > Add local repository > elige la carpeta > "create a repository" > Publish.
   (Así se incluye la carpeta oculta `.github`, que es la que compila.)
4. Abre la pestaña **Actions** de tu repositorio y espera a que terminen Windows y macOS.
5. Entra en la ejecución y descarga los archivos de **Artifacts**.

Si algo sale en rojo, abre ese paso, copia el error y pásamelo.

## 2. Instalar
Copia la carpeta `SUPER NOVA.vst3` completa a:
- Windows: `C:\Program Files\Common Files\VST3\`
- Mac: `/Library/Audio/Plug-Ins/VST3/`

En Mac, como no está firmado por Apple, abre Terminal y ejecuta:

    sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/SUPER NOVA.vst3"

Luego vuelve a escanear plugins en tu DAW.

## Controles
- **Tema**: seis círculos arriba (Salvia, Menta, Rubor, Coral, Arena, Perla). Se guarda con tu proyecto.
- **Drive**: empuja la señal hacia el techo. **Ceiling**: techo máximo. **Output**: volumen final.
- **Hard / Soft / Round** y **Softness**: forma del recorte.
- **Drum Mode**: Transient y Sustain (Attack y Release ajustan la detección).
- **OS**: sobremuestreo para reducir aliasing (Auto es lo recomendado).
- **Match**: compensa el Drive para comparar a volumen parecido. **Delta**: escucha lo recortado.
- **Stereo Link**, **Bypass**, **Reset Max**. Doble clic en una perilla la reinicia.

El True Peak es una estimación. Después del sobremuestreo hay un recorte de seguridad
para que las muestras nunca pasen el techo; con Output por encima de 0 dB sí subirán.

## Licencia
Usa JUCE 8 (AGPLv3 o licencia comercial). Si vas a venderlo o distribuirlo cerrado,
revisa https://juce.com/get-juce
