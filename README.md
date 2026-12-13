# AutoDeco (mod de Geode)

Geode **6.1.0** · Geometry Dash **2.2091** · requiere `geode.node-ids`

## Compilar con GitHub Actions
1. Crea un repositorio y sube **el contenido** de esta carpeta (incluida `.github`, que está oculta en algunos sistemas).
2. Abre la pestaña **Actions** y espera a que termine "Build AutoDeco".
3. Descarga el artefacto **AutoDeco**: contiene el `.geode` para todas las plataformas.

## Compilar en tu PC
```sh
geode sdk install && geode sdk update 6.1.0
geode sdk install-binaries
geode build
```

## Instalar
Copia el `.geode` en `Geometry Dash/geode/mods/` (o instálalo desde Geode en Android) y reinicia.

## Antes de publicar
Cambia `id` y `developer` en `mod.json` (`tuusuario.autodeco` es un marcador).
Para el índice oficial de Geode, además revisa sus reglas (logo, about, pruebas en juego).

## Uso
| Control | Qué hace |
|---|---|
| Estilo ◀ ▶ | Modern, Glow, Tech o los tuyos |
| Nuevo / Editar | Crea un estilo (o una copia de uno incorporado). "De selección" toma los IDs de los objetos seleccionados en el editor |
| Base / Detalle / Glow | Relleno usa Base; bordes y detalles usan Detalle; glow usa Glow |
| Capa editor | La deco va en esa capa; el glow en la siguiente |
| Optimizar | Une piezas contiguas (menos objetos) |
| Densidad / Variar | Cantidad de detalles y otra distribución |
| Aplicar | Decora la selección, reemplazando la deco que ya tuviera |
| Limpiar | Quita la deco de la selección (las piezas unidas que la tocan se quitan enteras) |
| Deshacer | Deshace la última acción de AutoDeco |

Consejo: activa *Blending* en el canal de Glow desde el menú de colores del nivel.

## Qué se considera estructura
Bloques sólidos y rompibles sin rotación libre. Se ignoran slopes, spikes y celdas que no estén casi llenas (un medio bloque suelto).

## Tests
```sh
g++ -std=c++20 tests/core_tests.cpp src/core/Planner.cpp -o core_tests && ./core_tests
```
