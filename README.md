# GNShop

Mini tienda homebrew para Nintendo DSi. El catálogo y los juegos se sirven desde GitHub Pages, sin servidor propio.

## Puesta en marcha

1. Crea un repositorio en GitHub. Con una cuenta gratuita debe ser **público** para usar Pages.
2. Sube todo el contenido de esta carpeta a la rama `main`, incluida la carpeta oculta `.github`. Lo más fácil es con **GitHub Desktop**.
3. En el repositorio: **Settings > Pages > Source: GitHub Actions**.
4. Pestaña **Actions**: ejecuta **Build catalog** con **Run workflow**.
5. Abre `https://TU_USUARIO.github.io/NOMBRE_REPO/catalog.json`. Debes ver el juego de ejemplo.
6. Edita `include/config.h` con esa dirección (sin `catalog.json`, terminada en `/`).
7. **Build DSi** compila la tienda: descarga `GNShop` desde los *artifacts* de la ejecución.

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

## Alcance
GNShop es solo para homebrew `.nds`. No admite ROMs comerciales.

## Instalación como boot.nds
1. En el PC, **copia** `sd:/boot.nds` (TWiLight) como `sd:/twilight.nds` y comprueba que la copia existe.
2. Solo entonces copia `GNShop.nds` como `sd:/boot.nds`.

No toques `ntrboot.nds` ni renombres o borres el `boot.nds` original sin tener antes la copia. `START` en el menú o `SELECT` al abrir vuelven a TWiLight.

## Actualizaciones
Se comprueban solo al entrar en la Tienda o desde Ajustes. Antes de reemplazar `boot.nds` se guarda `sd:/boot.bak.nds`. Si la app no arranca, en el PC copia `boot.bak.nds` como `boot.nds`.

## Datos en la SD
Los juegos siguen en `sd:/DSshopRoms/` y los datos en `sd:/_DSshop/` para no perder descargas ni partidas.

## Seguridad
El generador aleatorio de TLS usa solo temporizadores y reloj, así que su entropía es débil. Úsalo solo para el catálogo y descargas públicas, nunca para contraseñas ni datos privados. La verificación de certificados depende de la fecha de la consola.

## Licencias y créditos
El cargador de homebrew procede de devkitPro (nds-hb-menu y nds-bootloader), GPL-2.0 o posterior; la app compilada se distribuye bajo esos términos. También usa libnds, calico, dswifi y libfat (devkitPro y sus autores), mbedTLS (Apache-2.0 o GPL-2.0+) y cJSON (MIT).
