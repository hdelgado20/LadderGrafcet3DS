# Ladder y GRAFCET para Nintendo 3DS

Puerto nativo (C + libctru + citro2d) del editor/simulador HTML.

## Compilar con GitHub
1. Crea un repositorio en GitHub y sube **todo** el contenido de esta carpeta (incluida `.github/`).
2. Pestaña **Actions** → "Compilar 3DS" (se lanza sola al hacer push, o con *Run workflow*).
3. Al terminar, descarga los artefactos: `LadderGrafcet-cia` (.cia, para FBI) y `LadderGrafcet-3dsx` (Homebrew Launcher).

## Controles
- Pantalla táctil (abajo): botones de herramientas y entradas I; LEDs de Q/M.
- Cruceta: mover cursor (Ladder) / elegir etapa (GRAFCET). L/R: cambiar pestaña.
- En RUN, A sobre un contacto lo fuerza: 1 → 0 → libre.
- START: salir (guarda en `sdmc:/LadderGrafcet.sav`).
