# Kindle Sudoku — Portrait E-Ink Edition

Juego nativo de **Sudoku** en **C (C11)** para Kindle con jailbreak moderno (**firmware ≥ 5.16.3**, `armhf` hard-float, compatible con Scriptlets / Universal Hotfix / Jobman / kTerm).

Diseñado exclusivamente en **modo portrait**, con tipografía vectorial anti-aliased (**Roboto** embebida con `stb_truetype`), refrescos parciales e-ink mediante **FBInk**, **números pequeños en las esquinas (notas/guías)**, **generador aleatorio de 4 dificultades con solución única verificada**, e **importador de puzzles personalizados**.

---

## ¿Por qué C + Zig + FBInk?

Este proyecto reutiliza el mismo ecosistema nativo ya probado en `kindle-space-inpact`:
- Binario estático `ARMv7-A hard-float musl` compilado directamente desde Windows con `zig cc` (sin WSL, sin Docker, sin runtime pesado).
- Integración nativa con **FBInk** (soporte i.MX y MediaTek: PW4, Basic 10/11, PW5, Oasis 2/3, Scribe, PW6, Colorsoft).
- Espera basada en `poll()` sobre evdev: latencia instantánea al tocar y consumo casi nulo mientras piensas.
- Fuente TrueType embebida en el ejecutable (sin depender de rutas de fuentes externas).

---

## Características principales

- **Siempre en modo portrait**: adapta el tablero y controles a cualquier resolución Kindle (`600×800`, `1072×1448`, `1236×1648`, `1860×2480`, etc.), con opción de rotar `180°` si sujetas el Kindle al revés.
- **Números pequeños en la esquina (notas / candidatos)**:
  - Activa el botón **NOTAS** (el teclado numérico se transforma visualmente para indicar el modo guía).
  - Muestra hasta 9 candidatos en una cuadrícula `3×3` dentro de cada casilla vacía.
  - Cuando seleccionas un número, las **notas coincidentes se resaltan** automáticamente.
  - Botón **AUTO** para rellenar o actualizar todas las guías legales válidas en un toque.
  - **Auto-limpieza** opcional de notas relacionadas al colocar un número final.
- **Generador aleatorio de 4 niveles (100% solución única verificada)**:
  - **Fácil** (~38–42 pistas, singles)
  - **Medio** (~32–36 pistas, lógica media)
  - **Difícil** (~27–31 pistas, pares y bloqueos)
  - **Experto** (~23–27 pistas, avanzado)
  - Simetría rotacional de 180° en la mayoría de los tableros.
- **Puzzles personalizados (fuera de `documents/` para que NO salgan como libros)**:
  - Guarda y lee archivos `.txt`, `.sdm` o `.sdk` en **`/mnt/us/sudokus/`** (raíz del Kindle, igual que una carpeta `roms/`).
  - Formatos aceptados:
    1. Una línea de 81 caracteres (`0` o `.` para casilla vacía) + opcional `| Título`.
    2. Cuadrículas de 9 líneas (acepta espacios, `|`, `-`, `+`).
    3. Formato `.sdk` con cabecera `#D Título`.
  - Valida conflictos y solubilidad automáticamente, muestra dificultad estimada y marca `[✓]` los resueltos.
- **Creador de Sudokus integrado**:
  - Toca **`+ CREAR SUDOKU`** desde el menú principal o dentro de **`MIS PUZZLES`**.
  - Introduce tus pistas en la cuadrícula `9×9`, valida conflictos/unicidad/dificultad en vivo y guarda directamente en `/mnt/us/sudokus/mis_sudokus.txt`.
- **Deshacer agrupado (Undo)** de hasta 512 acciones: si colocar un número borró notas vecinas automáticamente, **DESH.** restaura tanto la casilla como las notas en un solo toque.
- **Auto-guardado atómico** en `/mnt/us/sudokus/.kindle_sudoku_save` (partida en curso, notas, cronómetro, opciones y puzzles resueltos).
- **Modos de refresco e-ink**: `GL16` (papel suave de 16 grises, por defecto), `DU4` (4 grises rápido) y `DU` (B/N ultrarrápido con patrones punteados).

---

## Instalación en tu Kindle

1. Compila y empaqueta:
   ```powershell
   python build.py package
   ```
2. Copia el contenido de `dist/` a la raíz del almacenamiento visible del Kindle (`/mnt/us/`):
   - `dist/documents/Sudoku.sh` → `/mnt/us/documents/Sudoku.sh` (único elemento en Biblioteca)
   - `dist/sudokus/` → `/mnt/us/sudokus/` (puzzles personalizados, no aparecen como libros)
   - `dist/games/kindle-sudoku/` → `/mnt/us/games/kindle-sudoku/`
3. Ábrelo desde la **Biblioteca** (tocando **Sudoku**) o desde **kTerm**:
   ```sh
   sh /mnt/us/games/kindle-sudoku/kterm_run.sh
   ```

---

## Compilación y pruebas en PC

```powershell
# Pruebas unitarias + previsualizaciones PNG (1072x1448, 1236x1648, 600x800, 1860x2480)
python build.py test

# Solo binario estático ARMv7hf para Kindle
python build.py kindle

# Generar ícono/portada y empaquetar dist/
python build.py package

# Limpiar artefactos
python build.py clean
```

Las capturas de previsualización se guardan en `build/frames/*/preview.png`.
