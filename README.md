# Kick generator

Generador de kicks (VST3, 64 bits, Windows) con 6 motores, onda base sine/triangle
y una interfaz de neones 3D inspirada en el trabajo de Ivan Navarro.
El autor (Giuzzepe) figura solo en los metadatos del plugin.

## Obtener el .vst3

1. Sube este repositorio a GitHub (la carpeta oculta `.github` incluida).
2. Pestana **Actions** -> ultima ejecucion con check verde -> abajo, **Artifacts** ->
   `KickGenerator-VST3-win64`.
3. Descomprime y copia la carpeta `Kick Generator.vst3` a
   `C:\Program Files\Common Files\VST3\`, y reescanea plugins en tu DAW.
4. Es un instrumento: cargalo en una pista MIDI y toca la nota C1 (nota 36 = tune).

## Controles

- **engine**: moog modular, arp 2600, arp 2500, phaseplant, digitakt y **acoustic**
  (modelado modal de un bombo real: modos inarmonicos de la membrana, resonancia de la
  caja, golpe de maza de fieltro y variacion humana entre golpes; la velocidad cambia el
  brillo). El selector wave no afecta a acoustic.
- **wave**: sine o triangle (onda base de los motores analogicos).
- **tune / decay / pitch env / output**: afinacion, duracion, barrido de pitch, volumen.
- **faders de efectos**: drive, clipper, bitcrush, sub, click, tone y ladder
  (filtro ladder estilo Moog de 4 polos; al subir el fader el corte baja de 20 kHz a ~120 Hz).
  Fader abajo = efecto apagado.
- **trigger**: dispara el kick con el raton.

## Fuente de las etiquetas

Liberation Sans Bold incrustada (Resources/LabelFont.ttf, licencia SIL OFL, muy parecida a
Helvetica Bold). Para usar Helvetica Bold original, reemplaza ese archivo por tu .ttf
licenciado con el mismo nombre y recompila.

## Notas legales

- Interfaz propia; el estilo neon es un homenaje estetico, no una copia de ninguna obra.
- Los nombres Moog, ARP, PhasePlant y Digitakt son marcas de sus duenos y solo describen el
  caracter aproximado del sonido; no hay codigo ni samples de esos instrumentos. Si vas a
  publicar o vender el plugin, usa nombres propios para los motores.
- JUCE se usa bajo licencia AGPLv3 o comercial.
