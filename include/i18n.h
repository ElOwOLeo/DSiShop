#pragma once
#define STRINGS(X) \
    X(TAB_ALL, "Todos", "All") X(TAB_INSTALLED, "Instalados", "Installed") X(TAB_UPDATES, "Updates", "Updates") \
    X(NOT_INSTALLED, "No instalado", "Not installed") X(INSTALLED, "Instalado", "Installed") X(UPDATE, "UPDATE", "UPDATE") \
    X(DOWNLOAD, "Descargar", "Download") X(DO_UPDATE, "Actualizar", "Update") X(DELETE, "Borrar", "Delete") \
    X(BACK, "Volver", "Back") X(CANCEL, "Cancelar", "Cancel") X(SETTINGS, "Ajustes", "Settings") \
    X(LANGUAGE, "Idioma", "Language") X(SOUND_ON, "Sonido: sí", "Sound: on") X(SOUND_OFF, "Sonido: no", "Sound: off") \
    X(CLEAR_CACHE, "Limpiar caché", "Clear cache") X(AUTHOR, "Autor", "Author") X(EMPTY, "No hay juegos aquí", "No games here") \
    X(CONFIRM, "¿Borrar este juego?", "Delete this game?") X(SAVES_KEPT, "Las partidas guardadas (.sav) se conservan.", "Save files (.sav) are kept.") \
    X(HINT, "A: ver  Y: recargar  START: salir", "A: view  Y: reload  START: exit") \
    X(PHASE3, "Las descargas llegan en la Fase 3", "Downloads arrive in Phase 3") \
    X(NO_SD, "No se detecta la tarjeta SD", "SD card not found") X(NO_CATALOG, "Falta el catálogo o está dañado", "Catalog missing or corrupt") \
    X(RELOADED, "Catálogo recargado", "Catalog reloaded") X(CACHE_CLEARED, "Caché borrada", "Cache cleared") \
    X(DELETED, "Juego borrado", "Game deleted") X(WRITE_ERROR, "Error al escribir en la SD", "SD write error") \
    X(NOT_DSI, "Aviso: no está en modo DSi", "Warning: not in DSi mode")

#define STRING_ID(id, es, en) STR_##id,
typedef enum { STRINGS(STRING_ID) STR_COUNT } StringId;

typedef enum { LANG_AUTO, LANG_ES, LANG_EN, LANG_COUNT } Language;

void i18nSetLanguage(Language language);
const char *tr(StringId id);
