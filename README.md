# DSshop

Mini tienda homebrew para Nintendo DSi. El catálogo y los juegos se sirven desde GitHub Pages, sin servidor propio.

## Puesta en marcha

1. Crea un repositorio en GitHub. Con una cuenta gratuita debe ser **público** para usar Pages.
2. Sube todo el contenido de esta carpeta a la rama `main`, incluida la carpeta oculta `.github`. Lo más fácil es con **GitHub Desktop**.
3. En el repositorio: **Settings > Pages > Source: GitHub Actions**.
4. Pestaña **Actions**: ejecuta **Build catalog** con **Run workflow**.
5. Abre `https://TU_USUARIO.github.io/NOMBRE_REPO/catalog.json`. Debes ver el juego de ejemplo.
6. Edita `include/config.h` con esa dirección (sin `catalog.json`, terminada en `/`).
7. **Build DSi** compila la tienda: descarga `DSshop` desde los *artifacts* de la ejecución.

## Agregar juegos

Mira [docs/info-format.md](docs/info-format.md).

## Probar el catálogo en tu PC (opcional)

```
pip install -r tools/requirements.txt
python tools/build_catalog.py
```

## Límites de GitHub

- La web de GitHub solo deja subir archivos de hasta 25 MB. Para juegos más grandes usa GitHub Desktop o `git`.
- GitHub rechaza archivos de más de 100 MB. No uses Git LFS: Pages no publica esos archivos.
- El sitio publicado no debe pasar de 1 GB, y hay un límite orientativo de 100 GB de descargas al mes.
- Publica solo juegos que sean tuyos o que tengas permiso de distribuir.

## Árbol

```
.github/workflows/   build-catalog.yml, build-dsi.yml
games/<id>/          un juego por carpeta
tools/               generador del catálogo
include/, source/    la tienda (por ahora, una pantalla de prueba)
examples/            código del juego de ejemplo
docs/                formato de info.txt
store.json           versión de la tienda (reservado para V2)
```

El `.nds` de ejemplo se compiló aparte a partir de `examples/hello-dsi/main.c`; no lo genera ningún workflow.

## Compilación y seguridad

La tienda se compila con devkitARM (`build-dsi`), con mbedTLS 3.6.4 construido y cacheado en el propio workflow.

**Limitación de entropía:** el generador aleatorio usado para TLS se alimenta solo de temporizadores y reloj, así que es débil. El certificado del servidor se verifica, pero la conexión es únicamente para el catálogo y las descargas públicas: no la uses para contraseñas ni datos privados.

La verificación de certificados depende de la fecha de la consola.

## Cargador de homebrew

`tools/build_loader.sh` descarga el cargador de devkitPro (nds-hb-menu y nds-bootloader), con licencia GPL-2.0-o-posterior. Si distribuyes la tienda compilada, debe cumplir esa licencia.
