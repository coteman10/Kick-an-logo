# PatchKick

Generador de kicks analógicos (VST3, 64 bits, Windows) con 5 motores de audio
y una matriz de parcheo para modulación cruzada.

## Cómo conseguir el .vst3 (sin instalar Visual Studio)

1. Crea una cuenta gratis en https://github.com
2. Crea un repositorio nuevo (privado si quieres) y sube TODA esta carpeta
   (incluida la carpeta oculta `.github`).
3. En el repositorio entra a la pestaña **Actions**. El build arranca solo
   (o pulsa **Run workflow**). Tarda ~10 minutos la primera vez.
4. Cuando termine, abre la ejecución y descarga el artefacto
   **PatchKick-VST3-win64**.
5. Descomprime y copia la carpeta `PatchKick.vst3` a
   `C:\Program Files\Common Files\VST3\`
6. Reescanea plugins en tu DAW. Es un instrumento: carga PatchKick en una
   pista MIDI y toca la nota C1 (nota 36 = frecuencia de TUNE).

## Cómo compilar en tu PC (opcional)

Requisitos: Visual Studio 2022 (carga "Desarrollo para escritorio con C++"),
CMake y Git.

    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release --target PatchKick_VST3

El resultado queda en `build/PatchKick_artefacts/Release/VST3/`.

## Cómo se usa

- **ENGINE**: Moog Modular, ARP 2600, ARP 2500, PhasePlant, Digitakt.
- **Pads** (DRIVE, CLIPPER, MB COMP, EQ, BITCRUSH, SUB, CLICK, TONE):
  clic = encender/apagar, arrastrar arriba/abajo = cantidad.
- **Círculos de arriba** (PITCH ENV, AMP ENV, LFO, NOISE, VELOCITY): son las
  fuentes de modulación. Clic en una fuente y luego clic en un pad = cable.
  Arrastrar la fuente = cantidad de modulación. Doble clic = quitar cable.
  Un cable también enciende el efecto aunque el pad esté apagado.
- **TRIGGER**: dispara el kick con el ratón.

## Notas legales

- La interfaz es un diseño propio inspirado en la idea de "knobs + matriz de
  parches", no una copia de ningún plugin comercial.
- Los nombres de los motores (Moog, ARP, PhasePlant, Digitakt) son marcas de
  sus dueños y aquí solo describen el carácter aproximado del sonido; no hay
  código ni samples de esos instrumentos. Si vas a publicar o vender el
  plugin, usa nombres propios para los motores.
- JUCE se usa bajo licencia AGPLv3 o comercial. Si distribuyes el plugin
  compilado, tienes que cumplir una de las dos.
- Helvetica no viene en Windows: JUCE usa Arial (muy parecida). Para
  Helvetica real necesitas licenciarla e incrustarla.
