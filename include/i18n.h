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
    X(SYNCING, "Actualizando catálogo...", "Updating catalog...") X(DOWNLOADING, "Descargando", "Downloading") \
    X(DONE, "Descarga completada", "Download complete") X(CANCELLED, "Cancelado", "Cancelled") X(RETRY, "Reintentar", "Retry") \
    X(ERR_WIFI, "Sin Wi-Fi. Configura una red 2.4 GHz WPA/WPA2 en las ranuras avanzadas (4 a 6) de la DSi.", "No Wi-Fi. Set up a 2.4 GHz WPA/WPA2 network in the DSi advanced slots (4 to 6).") \
    X(ERR_DNS, "Fallo de DNS. Revisa la conexión.", "DNS failed. Check the connection.") \
    X(ERR_CONNECT, "No se pudo conectar o se cortó la conexión.", "Could not connect or connection lost.") \
    X(ERR_CERT, "Certificado no válido. Revisa la fecha de la consola o cacert.pem.", "Invalid certificate. Check the console date or cacert.pem.") \
    X(ERR_CLOCK, "La fecha de la consola parece incorrecta. Ajústala en la configuración de la DSi y reintenta.", "The console date looks wrong. Set it in the DSi settings and retry.") \
    X(ERR_TLS, "Fallo de conexión segura (TLS).", "Secure connection (TLS) failed.") \
    X(ERR_TIMEOUT, "Tiempo de espera agotado.", "Connection timed out.") \
    X(ERR_HTTP, "El servidor no entregó el archivo.", "The server did not deliver the file.") \
    X(ERR_SPACE, "Espacio insuficiente en la SD.", "Not enough space on the SD card.") \
    X(ERR_CORRUPT, "Archivo incompleto o dañado (CRC32).", "Incomplete or corrupt file (CRC32).") \
    X(NO_SD, "No se detecta la tarjeta SD", "SD card not found") X(NO_CATALOG, "Falta el catálogo o está dañado", "Catalog missing or corrupt") \
    X(RELOADED, "Catálogo recargado", "Catalog reloaded") X(CACHE_CLEARED, "Caché borrada", "Cache cleared") \
    X(DELETED, "Juego borrado", "Game deleted") X(WRITE_ERROR, "Error al escribir en la SD", "SD write error") \
    X(HOME_LIBRARY, "Biblioteca / Mis juegos", "Library / My games") X(HOME_STORE, "Tienda", "Store") \
    X(PLAY, "Jugar ahora", "Play now") X(LAST_PLAYED, "Último jugado", "Last played") \
    X(LIBRARY_HINT, "A: jugar  B: menú", "A: play  B: menu") \
    X(LAUNCH_FAILED, "No se pudo abrir el .nds", "Could not launch the .nds") \
    X(CHECK_UPDATE, "Buscar actualización", "Check for update") X(UPDATE_FOUND, "Hay una nueva versión de GNShop.", "A new GNShop version is available.") \
    X(UPDATE_NOW, "Actualizar y reiniciar", "Update and restart") X(UP_TO_DATE, "Ya tienes la última versión", "Already up to date") \
    X(NO_TARGET, "Copia GNShop como sd:/boot.nds antes de actualizar.", "Copy GNShop as sd:/boot.nds before updating.") \
    X(LIBRARY, "Biblioteca", "Library") X(LIGHT, "Claro", "Light") X(DARK, "Oscuro", "Dark") \
    X(FREE, "Libre en SD:", "SD free:") X(GAMES, "juegos", "games") \
    X(SFX_OFF, "SFX: no", "SFX: off") X(SFX_MID, "SFX: medio", "SFX: mid") X(SFX_HIGH, "SFX: alto", "SFX: high") X(SFX_MAX, "SFX: máximo", "SFX: max") \
    X(MUSIC_OFF, "Música: no", "Music: off") X(MUSIC_LOW, "Música: baja", "Music: low") X(MUSIC_MID, "Música: media", "Music: mid") X(MUSIC_HIGH, "Música: alta", "Music: high") \
    X(OPEN_GIFT, "¡Toca el regalo o pulsa A!", "Tap the gift or press A!") \
    X(PLAY_NOW, "Jugar ahora", "Play now") X(CONTINUE, "Continuar", "Continue") \
    X(LOW_BATTERY, "Batería baja, ¿continuar igual?", "Low battery, continue anyway?") \
    X(MANAGE_SAVE, "Partida", "Save") \
    X(VERIFY, "Verificar", "Verify") \
    X(REPAIR, "Reparar", "Repair") \
    X(UTILITIES, "Utilidades", "Tools") \
    X(BACKUP, "Crear respaldo", "Create backup") \
    X(RESTORE, "Restaurar respaldo", "Restore backup") \
    X(DROP_BACKUP, "Borrar respaldo", "Delete backup") \
    X(ASK_RESTORE, "¿Reemplazar la partida actual con el respaldo?", "Replace the current save with the backup?") \
    X(ASK_DROP, "¿Borrar el respaldo?", "Delete the backup?") \
    X(HAS_SAVE, "Partida encontrada", "Save found") \
    X(NO_SAVE, "No hay partida", "No save file") \
    X(HAS_BACKUP, "Respaldo disponible", "Backup available") \
    X(NO_BACKUP, "Sin respaldo", "No backup") \
    X(VERIFYING, "Verificando...", "Verifying...") \
    X(VERIFIED, "Archivo verificado", "File verified") \
    X(DAMAGED, "El archivo no coincide o no se pudo leer. ¿Descargarlo de nuevo?", "The file does not match or cannot be read. Download it again?") \
    X(NO_HASH, "El catálogo no trae SHA-256", "The catalog has no SHA-256") \
    X(ROLLBACK, "Restaurar versión anterior", "Restore previous version") \
    X(ASK_ROLLBACK, "Se reemplazará sd:/boot.nds por el respaldo. ¿Continuar?", "sd:/boot.nds will be replaced by the backup. Continue?") \
    X(ROLLED_BACK, "Restaurada: reinicia", "Restored: restart") \
    X(STORAGE, "Almacenamiento", "Storage") \
    X(USE_GAMES, "Juegos", "Games") \
    X(USE_SAVES, "Partidas", "Saves") \
    X(USE_CACHE, "Caché de imágenes", "Image cache") \
    X(CLEAR_IMAGES, "Limpiar caché de imágenes", "Clear image cache") \
    X(LAN, "Receptor LAN", "LAN receiver") \
    X(LAN_WAIT, "Esperando envío...", "Waiting for a file...") \
    X(RECEIVED, "Archivo recibido", "File received") \
    X(GENERAL, "General", "General") \
    X(SYSTEM_TAB, "Sistema y red", "System & network") \
    X(SOURCES, "Fuentes de tienda", "Store sources") \
    X(USE, "Usar", "Use") \
    X(EDIT, "Editar", "Edit") \
    X(ADD, "Nueva fuente", "New source") \
    X(COPY_OFFICIAL, "Copiar oficial", "Copy official") \
    X(USE_OFFICIAL, "Volver a oficial", "Use official") \
    X(NAME_TITLE, "Nombre de la fuente", "Source name") \
    X(URL_TITLE, "URL base (https://)", "Base URL (https://)") \
    X(BAD_URL, "URL no válida: usa https://", "Invalid URL: use https://") \
    X(BAD_NAME, "Escribe un nombre sin |", "Type a name without |") \
    X(CHECKING, "Probando fuente...", "Testing source...") \
    X(ASK_SOURCE_DELETE, "¿Borrar esta fuente?", "Delete this source?") \
    X(TRUST, "Usa solo fuentes de confianza", "Only use sources you trust") \
    X(SOURCES_FULL, "No caben más fuentes", "No room for more sources") \
    X(SHIFT, "Mayús", "Shift") \
    X(SPACE, "Espacio", "Space") \
    X(WIPE, "Limpiar", "Clear") \
    X(ACCEPT, "Aceptar", "Accept") \
    X(SEARCH, "Buscar", "Search") \
    X(SEARCH_TITLE, "Buscar juego, autor o tag", "Search game, author or tag") \
    X(TAGS, "Tags", "Tags") \
    X(SORT_NAME, "A-Z", "A-Z") \
    X(SORT_RECENT, "Recientes", "Newest") \
    X(SORT_SIZE, "Tamaño", "Size") \
    X(SORT_UPDATES, "Updates", "Updates") \
    X(SORT_PLAYED, "Jugados", "Played") \
    X(NEW, "NUEVO", "NEW") \
    X(FAVORITES, "Favoritos", "Favorites") \
    X(FROM_STORE, "Tienda", "Store") \
    X(OTHERS, "Otros", "Others") \
    X(UPDATE_ALL, "Actualizar todo", "Update all") \
    X(ENQUEUE, "+ Cola", "+ Queue") \
    X(QUEUE, "Cola de descargas", "Download queue") \
    X(QUEUED, "Añadido a la cola", "Added to queue") \
    X(ALREADY_QUEUED, "Ya está en la cola", "Already queued") \
    X(START, "Iniciar", "Start") \
    X(EMPTY_QUEUE, "Vaciar", "Clear") \
    X(SKIP, "Saltar (B)", "Skip (B)") \
    X(CANCEL_ALL, "Todo", "All") \
    X(SUMMARY, "Resumen", "Summary") \
    X(COMPLETED, "OK", "OK") \
    X(FAILED, "Fallos", "Failed") \
    X(SKIPPED, "Saltados", "Skipped") \
    X(OPEN_GIFTS, "Abrir regalos", "Open gifts") \
    X(NEXT_GIFT, "Siguiente regalo", "Next gift") \
    X(DIAGNOSTICS, "Diagnóstico", "Diagnostics") \
    X(OFFLINE, "desconectado", "offline") \
    X(USE_ROMS, "Juegos y partidas", "Games and saves") \
    X(BATTERY, "Batería", "Battery") \
    X(CHARGING, "cargando", "charging") \
    X(SOURCE, "Fuente", "Source") \
    X(OFFICIAL, "Oficial", "Official") \
    X(CUSTOM, "Personalizada", "Custom") \
    X(REFRESH, "Refrescar", "Refresh") \
    X(PROFILE, "Perfil y logros", "Profile") \
    X(RENAME, "Cambiar nombre", "Rename") \
    X(LAUNCHES, "Partidas", "Launches") \
    X(PLAY_TIME, "Tiempo", "Time") \
    X(SEND, "Enviar a otra DSi", "Send to another DSi") \
    X(CHOOSE_FILE, "Elige un archivo", "Choose a file") \
    X(SEARCHING, "Buscando DSi...", "Searching...") \
    X(CHOOSE_PEER, "Elige el receptor", "Choose receiver") \
    X(NO_PEERS, "No se encontró ningún receptor", "No receiver found") \
    X(SEARCH_AGAIN, "Buscar", "Search") \
    X(MANUAL_IP, "IP manual", "Manual IP") \
    X(BAD_IP, "IP no válida", "Invalid IP") \
    X(HASHING, "Calculando SHA-256...", "Hashing...") \
    X(SENDING, "Enviando...", "Sending...") \
    X(SENT, "Enviado y verificado", "Sent and verified") \
    X(ACH_DOWNLOAD, "Logro: Primera descarga", "Badge: First download") \
    X(ACH_SHELF, "Logro: 5 juegos en biblioteca", "Badge: 5 games in library") \
    X(ACH_COMPLETE, "Logro: Colección completa", "Badge: Full collection") \
    X(ACH_UPDATE_ALL, "Logro: Actualizar todo", "Badge: Update all used") \
    X(ACH_SOURCE, "Logro: Fuente personalizada", "Badge: Custom source") \
    X(ACH_HOUR, "Logro: 1 hora de juego", "Badge: 1 hour played") \
    X(ACH_GIFT, "Logro: Primer regalo abierto", "Badge: First gift opened") \
    X(ACH_STARS, "Logro: Récord de estrellas", "Badge: Star record") \
    X(UPDATE_PILL, "Update", "Update") \
    X(UPDATE_HINT, "Hay update: Ajustes > Sistema", "Update: Settings > System") \
    X(INSTALLED_COUNT, "Instalados", "Installed") \
    X(PENDING_UPDATES, "Updates", "Updates") \
    X(NEWEST, "Nuevo:", "New:") \
    X(SCREEN_TAB, "Pantalla", "Screen") \
    X(SYSTEM_SHORT, "Sistema", "System") \
    X(MUTE, "Silenciar", "Mute") \
    X(UNMUTE, "Activar sonido", "Unmute") \
    X(SAVER_OFF, "Reposo: no", "Saver: off") \
    X(SAVER_1, "Reposo: 1 min", "Saver: 1 min") \
    X(SAVER_2, "Reposo: 2 min", "Saver: 2 min") \
    X(SAVER_5, "Reposo: 5 min", "Saver: 5 min") \
    X(STYLE_BLACK, "Negro", "Black") \
    X(STYLE_STARS, "Estrellas", "Stars") \
    X(STYLE_ICONS, "Iconos", "Icons") \
    X(THEME_AUTO, "Auto", "Auto") \
    X(THEME_EMERALD, "Esmeralda", "Emerald") \
    X(THEME_SUNSET, "Atardecer", "Sunset") \
    X(THEME_PURPLE, "Púrpura", "Purple") \
    X(POWER, "Energía", "Power") \
    X(SHUTDOWN, "Apagar consola", "Power off") \
    X(RESTART, "Reiniciar GNShop", "Restart GNShop") \
    X(POWER_AGAIN, "SELECT otra vez: cancelar y energía", "SELECT again: cancel and power") \
    X(RENAME_SHORT, "Nombre", "Name") \
    X(BIRTHDAY, "Cumple", "Birthday") \
    X(BIRTHDAY_TITLE, "Cumpleaños DD/MM (vacío: no)", "Birthday DD/MM (empty: off)") \
    X(BAD_DATE, "Fecha no válida", "Invalid date") \
    X(HAPPY_BIRTHDAY, "¡Feliz cumpleaños,", "Happy birthday,") \
    X(HAPPY_YEAR, "¡Feliz año,", "Happy New Year,") \
    X(HELLO, "Hola", "Hello") \
    X(VIEW_AS_LIST, "Vista: lista", "View: list") X(VIEW_AS_CAROUSEL, "Vista: carrusel", "View: carousel") \
    X(UPDATED, "¡Actualizado a Build", "Updated to Build") \
    X(ACCENT, "Color de acento", "Accent color") X(DETAILS, "Detalles", "Details") \
    X(KEEP_SAVE, "Borrar y conservar .sav", "Delete, keep .sav") X(ERASE_SAVE, "Borrar juego y .sav", "Delete game and .sav") \
    X(NOT_DSI, "Aviso: no está en modo DSi", "Warning: not in DSi mode")

#define STRING_ID(id, es, en) STR_##id,
typedef enum { STRINGS(STRING_ID) STR_COUNT } StringId;

typedef enum { LANG_AUTO, LANG_ES, LANG_EN, LANG_COUNT } Language;

void i18nSetLanguage(Language language);
const char *tr(StringId id);
