# Cómo agregar o actualizar un juego

Cada juego es una carpeta `games/<id>/` con exactamente 4 archivos:

| Archivo | Qué es |
|---|---|
| `icon.png` o `icon.jpg` | Ícono. Ideal cuadrado. Se convierte a 32x32. |
| `cover.png` o `cover.jpg` | Carátula. Ideal 4:3. Se convierte a 128x96 (con bordes si no es 4:3). |
| `info.txt` | Datos del juego (UTF-8). |
| `<nombre>.nds` | El juego, sin .zip. |

## info.txt

Una pareja `clave=valor` por línea. Todas son obligatorias.

| Clave | Regla | Ejemplo |
|---|---|---|
| `id` | Minúsculas, números y guiones. Igual al nombre de la carpeta. Nunca cambia. Máx. 48. | `hello-dsi` |
| `name` | Nombre visible. Máx. 48. | `Hola DSi` |
| `author` | Autor. Máx. 48. | `Equipo DSshop` |
| `version` | Texto visible. Máx. 16. | `1.0` |
| `version_code` | Entero que sube en cada actualización. | `1` |
| `file` | Nombre exacto del .nds: sin espacios ni tildes. Máx. 64. No puede repetirse entre juegos. | `hello-dsi.nds` |
| `description` | Una sola línea. Máx. 300. | `Juego de ejemplo.` |

## Campos opcionales

| Clave | Regla | Ejemplo |
|---|---|---|
| `tags` | Separados por coma. Máx. 15 por tag y 95 en total. | `1P,Accion,DSi` |
| `players` | Máx. 8. | `1P` |
| `added_date` | Fecha `YYYY-MM-DD`. | `2027-01-01` |
| `changelog` | Una línea, máx. 160. | `Corrige el audio.` |
| `screenshots` | Hasta 3 archivos de la carpeta, de 128x96 exactos. | `shot1.png,shot2.png` |

`description`, `changelog`, `tags` y `players` solo admiten caracteres Latin-1. Las capturas se publican como `assets/<id>/shotN.bin`.

## Actualizar un juego

1. Reemplaza el `.nds` (con el **mismo nombre**, así se conserva la partida guardada).
2. Sube `version_code` en 1 y cambia `version`.
3. Haz commit y push.

## Qué se publica

```
catalog.json
assets/<id>/icon.bin    2048 bytes
assets/<id>/cover.bin   24576 bytes
games/<id>/<file>.nds
```

Las imágenes son píxeles de 16 bits, little-endian, en el orden nativo de la DS:
bit 15 = opaco, bits 14-10 = azul, 9-5 = verde, 4-0 = rojo.

Las rutas de `catalog.json` son relativas a la URL base de la tienda.
