# ADRIANMUSICVOX 1.0.0

Efecto para stutters vocales: VST3, AU (macOS) y Standalone. C++17, JUCE 8.0.9 y CMake.

## Compilar

Necesitas CMake 3.22 o superior, Git e internet la primera vez (descarga JUCE).
Para usar una copia local de JUCE, agrega `-DJUCE_DIR=/ruta/a/JUCE`.

### Windows
Instala Visual Studio 2022 con "Desarrollo para el escritorio con C++" y CMake. En la carpeta del proyecto:

    cmake -S . -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release --parallel

Copia `build\AdrianMusicVox_artefacts\Release\VST3\ADRIANMUSICVOX.vst3` a `C:\Program Files\Common Files\VST3\`.
El Standalone queda en `...\Release\Standalone\`.

### macOS
Instala Xcode y CMake. Sale un binario universal (Apple Silicon e Intel).

    cmake -S . -B build -G Xcode
    cmake --build build --config Release --parallel

Copia desde `build/AdrianMusicVox_artefacts/Release/`:
- `VST3/ADRIANMUSICVOX.vst3` a `~/Library/Audio/Plug-Ins/VST3/`
- `AU/ADRIANMUSICVOX.component` a `~/Library/Audio/Plug-Ins/Components/`

Valida el AU con `auval -v aufx Amvx Admu`. Para distribuirlo a otras personas tendrás que firmarlo y notarizarlo.

### Sin instalar compiladores
Sube esta carpeta a un repositorio de GitHub y ejecuta el flujo `build` en la pestaña Actions
(`.github/workflows/build.yml`). Al terminar puedes descargar los binarios de Windows y macOS.

## Pruebas

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DAMV_BUILD_TESTS=ON
    cmake --build build --config Release
    ./build/AmvTests            (Windows: build\Release\AmvTests.exe)
    pluginval --strictness-level 10 --validate <ruta al .vst3>

## Uso
1. **CAPTURE** graba la entrada (máx. 12 s); púlsalo otra vez para terminar. El DAW debe estar procesando audio en la pista.
2. Ajusta la selección: arrastra las asas, muévela o dibuja una nueva sobre la onda.
3. **PLAY WORD** oye la selección limpia; **PREVIEW** oye el stutter. Volver a pulsar detiene.
4. **DRAG TO DAW**: arrastra el botón hasta una pista.

En **Standalone** la entrada arranca silenciada para evitar acoples: pulsa *Settings...* en la barra amarilla,
desmarca *Mute audio input* y usa audífonos. BPM: arrastra la caja o haz doble clic para escribirlo.

Perillas: doble clic restablece, Shift + arrastrar ajusta fino. Al pasar el ratón muestran su valor.

## Decisiones de diseño (cámbialas si quieres otra cosa)
- Sin reproducir, el audio de entrada pasa intacto. Al reproducir, sustituye a la entrada.
- FADE IN: 0 % no aplica subida; 100 % sube desde silencio; 50 % sube desde la mitad.
- PAN usa potencia constante normalizada: centro a 0 dB y +3 dB en un extremo.
- BACKVERB se coloca antes del stutter, así que el WAV exportado empieza antes que la palabra
  (entre 0,2 y 2 s según SIZE). Adelanta el clip en la pista para que la palabra caiga a tiempo.
- Con CHORUS o PHONE se añaden 60 ms de cola.
- El WAV es estéreo, 24 bits. Por encima de 0 dBFS recorta: baja OUTPUT si hace falta.
- Si cambias REPEATS, RATE o el encendido de un efecto durante PREVIEW, el largo se actualiza al volver a pulsarlo.

## Estructura
    CMakeLists.txt
    Source/PluginProcessor.*      captura, parámetros, estado, exportación
    Source/PluginEditor.*         ventana y distribución
    Source/dsp/StutterEngine.*    stutter, chorus, phone, fade, pan (tiempo real y exportación)
    Source/dsp/ClipTools.*        detección de palabra, backverb, remuestreo
    Source/dsp/Clip.h             datos que lee el hilo de audio
    Source/ui/                    tema, controles, onda, ajustes
    tests/Tests.cpp               pruebas automáticas
    assets/fonts/                 Barlow (SIL Open Font License, ver OFL.txt)

## Licencias
La interfaz se dibuja por código; no hay imágenes ni presets de terceros.
JUCE tiene licencia doble (AGPLv3 o comercial): revisa sus condiciones en juce.com antes de vender
o distribuir el plugin. Las fuentes Barlow son de libre distribución; incluye `OFL.txt`.
