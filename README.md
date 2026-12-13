# Kick Generator

by Giuzzepe. Generador de kicks analogicos (VST3, 64 bits, Windows) con 5 motores,
onda base SINE/TRIANGLE y una matriz de cables para modulacion cruzada.

## Obtener el .vst3

1. Sube este repositorio a GitHub (la carpeta oculta `.github` incluida).
2. Pestana **Actions** -> ultima ejecucion con check verde -> abajo, **Artifacts** ->
   `KickGenerator-VST3-win64`.
3. Descomprime y copia la carpeta `Kick Generator.vst3` a
   `C:\Program Files\Common Files\VST3\`, y reescanea plugins en tu DAW.
4. Es un instrumento: cargalo en una pista MIDI y toca la nota C1 (nota 36 = TUNE).

## Controles

- **ENGINE**: Moog Modular, ARP 2600, ARP 2500, PhasePlant, Digitakt.
- **WAVE**: SINE o TRIANGLE (onda base del kick).
- **TUNE / DECAY / PITCH ENV / OUTPUT**: afinacion, duracion, barrido de pitch, volumen.
- **8 faders de efectos**: DRIVE, CLIPPER, MB COMP, EQ, BITCRUSH, SUB, CLICK, TONE.
  Fader abajo = efecto apagado.
- **Circulos de arriba** (PITCH ENV, AMP ENV, LFO, NOISE, VELOCITY): fuentes de modulacion.
  Arrastra un circulo hasta el hoyito de un fader para conectar un cable; el fader
  muestra una marca que se mueve con la modulacion. Clic en el circulo = cambia la
  cantidad (25/50/75/100%), rueda del raton tambien. Clic derecho o soltar el cable
  en el vacio = quitar cable.
- **TRIGGER**: dispara el kick con el raton.

## Fuente de las etiquetas

La interfaz usa Liberation Sans Bold incrustada (Resources/LabelFont.ttf, licencia SIL OFL,
muy parecida a Helvetica Bold). Para usar Helvetica Bold original, reemplaza ese archivo por
tu .ttf licenciado con el mismo nombre y recompila.

## Notas legales

- Interfaz propia, no una copia de ningun plugin comercial.
- Los nombres Moog, ARP, PhasePlant y Digitakt son marcas de sus duenos y solo describen el
  caracter aproximado del sonido; no hay codigo ni samples de esos instrumentos. Si vas a
  publicar o vender el plugin, usa nombres propios para los motores.
- JUCE se usa bajo licencia AGPLv3 o comercial.
