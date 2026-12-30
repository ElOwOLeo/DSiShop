#include <stdio.h>
#include <stdlib.h>

#include <nds.h>

#include "gfx.h"
#include "i18n.h"
#include "library.h"
#include "storage.h"
#include "sync.h"
#include "update.h"

typedef enum { VIEW_LIST, VIEW_DETAIL, VIEW_SETTINGS, VIEW_CONFIRM, VIEW_BUSY, VIEW_ERROR, VIEW_HOME, VIEW_LIBRARY, VIEW_UPDATE } View;
typedef enum { ACT_TAB_ALL, ACT_TAB_INSTALLED, ACT_TAB_UPDATES, ACT_RELOAD, ACT_SETTINGS, ACT_PRIMARY, ACT_DELETE, ACT_BACK, ACT_CONFIRM, ACT_LANGUAGE, ACT_SOUND, ACT_CLEAR, ACT_RETRY, ACT_LIBRARY, ACT_STORE, ACT_TWILIGHT, ACT_PLAY, ACT_CHECK, ACT_INSTALL } Action;

typedef struct {
    int x, y, width, height;
    const char *label;
    u16 color;
    Action action;
} Button;

#define ROW_HEIGHT 36
#define ROWS 4
#define LIST_TOP 28

static View view;
static int tab, selected, scroll, focus, messageFrames;
static int visible[MAX_GAMES];
static int visibleCount;
static StringId message;
static bool sdReady;
static uint64_t freeBytes;
static UpdateInfo update;
static const char *selfPath;
static uint32_t transferTotal;
static char transferName[64];
static bool downloading, cancelRequested;
static NetError lastError;
static unsigned startFrame, drawnFrame;
static int toneFrames;
static int tone;

static void notify(StringId id)
{
    message = id;
    messageFrames = 180;
}

static void beep(int frequency)
{
    if (!settings.sound)
        return;
    if (toneFrames)
        soundKill(tone);
    tone = soundPlayPSG(DutyCycle_50, frequency, 40, 64);
    toneFrames = 5;
}

static void vblank(void)
{
    frameCount++;
    if (toneFrames && --toneFrames == 0)
        soundKill(tone);
}

static Game *current(void)
{
    return selected < visibleCount ? &games[visible[selected]] : NULL;
}

static void filter(void)
{
    visibleCount = 0;
    for (int i = 0; i < gameCount; i++)
        if (tab == 0 || (tab == 1 && games[i].state != GAME_NOT_INSTALLED) || (tab == 2 && games[i].state == GAME_UPDATE))
            visible[visibleCount++] = i;
    if (selected >= visibleCount)
        selected = visibleCount ? visibleCount - 1 : 0;
    if (scroll > visibleCount - ROWS)
        scroll = visibleCount > ROWS ? visibleCount - ROWS : 0;
}

static void reload(void)
{
    if (!sdReady)
    {
        notify(STR_NO_SD);
        return;
    }
    notify(storageLoadCatalog() ? STR_RELOADED : STR_NO_CATALOG);
    freeBytes = storageFreeBytes();
    filter();
}

static void formatSize(char *out, size_t length, uint64_t bytes)
{
    if (bytes >= 1ULL << 30)
        snprintf(out, length, "%lu.%lu GB", (unsigned long)(bytes >> 30), (unsigned long)((bytes >> 20 & 1023) * 10 >> 10));
    else if (bytes >= 1 << 20)
        snprintf(out, length, "%lu.%lu MB", (unsigned long)(bytes >> 20), (unsigned long)((bytes >> 10 & 1023) * 10 >> 10));
    else
        snprintf(out, length, "%lu KB", (unsigned long)((bytes + 1023) >> 10));
}

static StringId stateName(const Game *game)
{
    return game->state == GAME_UPDATE ? STR_UPDATE : game->state == GAME_INSTALLED ? STR_INSTALLED : STR_NOT_INSTALLED;
}

static u16 stateColor(const Game *game)
{
    return game->state == GAME_UPDATE ? AMBER : game->state == GAME_INSTALLED ? GREEN : GRAY;
}

static void badge(int x, int y, const Game *game)
{
    const char *label = tr(stateName(game));
    gfxCard(x, y, gfxTextWidth(label) + 8, 14, stateColor(game));
    gfxText(x + 4, y + 2, label, WHITE, 100);
}

static void image(int x, int y, int width, int height, const char *kind, const char *id)
{
    static u16 pixels[128 * 96];
    if (storageLoadImage(kind, id, pixels, width * height))
    {
        gfxImage(x, y, width, height, pixels);
        return;
    }
    gfxRect(x, y, width, height, SHADOW);
    gfxText(x + width / 2 - 3, y + height / 2 - 5, "?", WHITE, 6);
}

static int librarySelected, libraryScroll;

static void drawHeader(void)
{
    gfxTarget(SCREEN_TOP);
    gfxRect(0, 0, 256, 192, SKY);
    gfxRect(0, 0, 256, 20, CYAN);
    gfxText(6, 5, "GNShop", WHITE, 60);
}

static void drawTop(void)
{
    if (view == VIEW_HOME || view == VIEW_LIBRARY)
    {
        drawHeader();
        if (view == VIEW_LIBRARY && librarySelected < libraryCount)
        {
            LibraryEntry *item = &library[librarySelected];
            gfxCard(12, 50, 232, 90, WHITE);
            gfxWrap(20, 62, item->title, INK, 216, 3);
            gfxText(20, 104, item->file, GRAY, 216);
            if (item->lastPlayed)
                gfxText(20, 118, tr(STR_LAST_PLAYED), GREEN, 216);
        }
        return;
    }
    char text[64], size[24];
    Game *game = current();
    int updates = 0;
    for (int i = 0; i < gameCount; i++)
        updates += games[i].state == GAME_UPDATE;
    gfxTarget(SCREEN_TOP);
    gfxRect(0, 0, 256, 192, SKY);
    gfxRect(0, 0, 256, 20, CYAN);
    gfxText(6, 5, "GNShop", WHITE, 60);
    for (int i = 0; i < 3; i++)
        gfxRect(58 + i * 5, 12 - i * 3, 3, 3 + i * 3, netOnline() ? WHITE : GRAY);
    snprintf(text, sizeof(text), "Updates: %d", updates);
    gfxText(84, 5, text, WHITE, 90);
    formatSize(size, sizeof(size), freeBytes);
    gfxText(250 - gfxTextWidth(size), 5, size, WHITE, 80);
    if (!game)
        return;
    gfxCard(6, 26, 244, 160, WHITE);
    image(12, 32, 128, 96, "covers", game->id);
    int line = gfxWrap(146, 32, game->name, INK, 100, 3);
    gfxText(146, 36 + line * 11, game->author, GRAY, 100);
    if (game->state == GAME_UPDATE)
        snprintf(text, sizeof(text), "v%s -> v%s", game->localVersion, game->version);
    else
        snprintf(text, sizeof(text), "v%s", game->version);
    gfxText(146, 47 + line * 11, text, BLUE, 100);
    formatSize(size, sizeof(size), game->size);
    gfxText(146, 58 + line * 11, size, INK, 100);
    badge(146, 112, game);
    gfxWrap(12, 134, game->description, INK, 232, 4);
}

static int buttons(Button *out)
{
    Game *game = current();
    int count = 0;
    if (view == VIEW_LIST)
    {
        out[count++] = (Button){ 2, 3, 62, 20, tr(STR_TAB_ALL), tab == 0 ? BLUE : CYAN, ACT_TAB_ALL };
        out[count++] = (Button){ 67, 3, 74, 20, tr(STR_TAB_INSTALLED), tab == 1 ? BLUE : CYAN, ACT_TAB_INSTALLED };
        out[count++] = (Button){ 144, 3, 56, 20, tr(STR_TAB_UPDATES), tab == 2 ? BLUE : CYAN, ACT_TAB_UPDATES };
        out[count++] = (Button){ 205, 3, 22, 20, "Y", GRAY, ACT_RELOAD };
        out[count++] = (Button){ 231, 3, 22, 20, "*", GRAY, ACT_SETTINGS };
    }
    else if (view == VIEW_DETAIL && game)
    {
        int y = 50;
        if (game->state != GAME_NOT_INSTALLED)
            out[count++] = (Button){ 28, y, 200, 26, tr(STR_PLAY), GREEN, ACT_PLAY }, y += 30;
        if (game->state != GAME_INSTALLED)
            out[count++] = (Button){ 28, y, 200, 26, tr(game->state == GAME_UPDATE ? STR_DO_UPDATE : STR_DOWNLOAD), BLUE, ACT_PRIMARY }, y += 30;
        if (game->state != GAME_NOT_INSTALLED)
            out[count++] = (Button){ 28, y, 200, 26, tr(STR_DELETE), CORAL, ACT_DELETE }, y += 30;
        out[count++] = (Button){ 28, y, 200, 26, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_HOME)
    {
        out[count++] = (Button){ 20, 24, 216, 40, tr(STR_HOME_LIBRARY), GREEN, ACT_LIBRARY };
        out[count++] = (Button){ 20, 76, 216, 40, tr(STR_HOME_STORE), BLUE, ACT_STORE };
        out[count++] = (Button){ 20, 128, 216, 40, "TWiLight Menu++", GRAY, ACT_TWILIGHT };
    }
    else if (view == VIEW_CONFIRM)
    {
        out[count++] = (Button){ 28, 102, 200, 32, tr(STR_CANCEL), GRAY, ACT_BACK };
        out[count++] = (Button){ 28, 144, 200, 32, tr(STR_DELETE), CORAL, ACT_CONFIRM };
    }
    else if (view == VIEW_SETTINGS)
    {
        static char language[32];
        const char *names[LANG_COUNT] = { "Auto", "Español", "English" };
        snprintf(language, sizeof(language), "%s: %s", tr(STR_LANGUAGE), names[settings.language]);
        out[count++] = (Button){ 28, 24, 200, 26, language, BLUE, ACT_LANGUAGE };
        out[count++] = (Button){ 28, 56, 200, 26, tr(settings.sound ? STR_SOUND_ON : STR_SOUND_OFF), BLUE, ACT_SOUND };
        out[count++] = (Button){ 28, 88, 200, 26, tr(STR_CLEAR_CACHE), AMBER, ACT_CLEAR };
        out[count++] = (Button){ 28, 120, 200, 26, tr(STR_CHECK_UPDATE), GREEN, ACT_CHECK };
        out[count++] = (Button){ 28, 152, 200, 22, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_UPDATE)
    {
        out[count++] = (Button){ 28, 102, 200, 32, tr(STR_UPDATE_NOW), BLUE, ACT_INSTALL };
        out[count++] = (Button){ 28, 144, 200, 32, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_BUSY)
        out[count++] = (Button){ 28, 144, 200, 32, tr(STR_CANCEL), CORAL, ACT_BACK };
    else if (view == VIEW_ERROR)
    {
        out[count++] = (Button){ 28, 102, 200, 32, tr(STR_RETRY), BLUE, ACT_RETRY };
        out[count++] = (Button){ 28, 144, 200, 32, tr(STR_BACK), GRAY, ACT_BACK };
    }
    return count;
}

static StringId errorText(NetError error)
{
    static const StringId texts[] = { STR_DONE, STR_ERR_WIFI, STR_ERR_DNS, STR_ERR_CONNECT, STR_ERR_CERT, STR_ERR_TLS,
        STR_ERR_TIMEOUT, STR_ERR_HTTP, STR_WRITE_ERROR, STR_ERR_SPACE, STR_ERR_CORRUPT, STR_CANCELLED, STR_ERR_CLOCK };
    return texts[error];
}

static void drawProgress(void)
{
    gfxText(12, 12, tr(downloading ? STR_DOWNLOADING : STR_SYNCING), INK, 232);
    if (!downloading || !transferTotal)
        return;
    char text[80], done[24], total[24];
    unsigned percent = (uint64_t)transferred * 100 / transferTotal;
    unsigned frames = frameCount - startFrame;
    gfxWrap(12, 30, transferName, INK, 232, 2);
    gfxRect(12, 62, 232, 16, SHADOW);
    gfxRect(12, 62, percent * 232 / 100, 16, BLUE);
    formatSize(done, sizeof(done), transferred);
    formatSize(total, sizeof(total), transferTotal);
    snprintf(text, sizeof(text), "%u%%  %s / %s", percent, done, total);
    gfxText(12, 86, text, INK, 232);
    snprintf(text, sizeof(text), "%u KB/s", frames ? (unsigned)((uint64_t)transferred * 60 / frames / 1024) : 0);
    gfxText(12, 100, text, GRAY, 232);
}

static void drawBottom(void)
{
    Button list[5];
    int count = buttons(list);
    Game *game = current();
    gfxTarget(SCREEN_BOTTOM);
    gfxRect(0, 0, 256, 192, SKY);
    for (int i = 0; i < count; i++)
    {
        Button *button = &list[i];
        if (view != VIEW_LIST && i == focus)
            gfxRect(button->x - 3, button->y - 3, button->width + 6, button->height + 6, INK);
        gfxCard(button->x, button->y, button->width, button->height, button->color);
        gfxText(button->x + (button->width - gfxTextWidth(button->label)) / 2, button->y + button->height / 2 - 5, button->label, WHITE, button->width);
    }
    if (view == VIEW_LIST)
    {
        for (int row = 0; row < ROWS && scroll + row < visibleCount; row++)
        {
            Game *item = &games[visible[scroll + row]];
            int y = LIST_TOP + row * ROW_HEIGHT;
            gfxCard(4, y, 240, 32, scroll + row == selected ? COLOR(190, 232, 255) : WHITE);
            image(6, y, 32, 32, "icons", item->id);
            gfxText(44, y + 5, item->name, INK, 192);
            char size[24], text[48];
            formatSize(size, sizeof(size), item->size);
            snprintf(text, sizeof(text), "v%s  %s", item->version, size);
            gfxText(44, y + 18, text, GRAY, 110);
            badge(160, y + 16, item);
        }
        if (!visibleCount)
            gfxText(20, 80, tr(STR_EMPTY), GRAY, 230);
        if (visibleCount > ROWS)
        {
            gfxRect(250, LIST_TOP, 4, ROWS * ROW_HEIGHT, SHADOW);
            gfxRect(250, LIST_TOP + scroll * ROWS * ROW_HEIGHT / visibleCount, 4, ROWS * ROWS * ROW_HEIGHT / visibleCount, CYAN);
        }
        gfxText(6, 178, tr(STR_HINT), GRAY, 250);
    }
    else if (view == VIEW_DETAIL && game)
    {
        gfxWrap(12, 12, game->name, INK, 232, 2);
        badge(12, 38, game);
    }
    else if (view == VIEW_CONFIRM && game)
    {
        gfxText(12, 12, tr(STR_CONFIRM), CORAL, 232);
        gfxWrap(12, 30, game->name, INK, 232, 2);
        gfxWrap(12, 58, tr(STR_SAVES_KEPT), INK, 232, 3);
    }
    else if (view == VIEW_SETTINGS)
    {
        char builds[48];
        gfxText(12, 8, tr(STR_SETTINGS), INK, 232);
        snprintf(builds, sizeof(builds), "Build %d / web %d", APP_BUILD, update.build);
        gfxText(244 - gfxTextWidth(builds), 8, builds, GRAY, 160);
    }
    else if (view == VIEW_LIBRARY)
    {
        for (int row = 0; row < 5 && libraryScroll + row < libraryCount; row++)
        {
            int index = libraryScroll + row;
            gfxCard(6, 6 + row * 32, 242, 27, index == librarySelected ? COLOR(190, 232, 255) : WHITE);
            gfxText(14, 14 + row * 32, library[index].title, library[index].lastPlayed ? GREEN : INK, 226);
        }
        if (!libraryCount)
            gfxText(20, 80, tr(STR_EMPTY), GRAY, 230);
        gfxText(6, 178, tr(STR_LIBRARY_HINT), GRAY, 250);
    }
    else if (view == VIEW_UPDATE)
        gfxWrap(12, 24, tr(STR_UPDATE_FOUND), INK, 232, 4);
    else if (view == VIEW_BUSY)
        drawProgress();
    else if (view == VIEW_ERROR)
        gfxWrap(12, 24, tr(errorText(lastError)), CORAL, 232, 6);
    if (messageFrames > 0 || !isDSiMode())
    {
        gfxRect(0, 176, 256, 16, INK);
        gfxText(4, 179, tr(messageFrames > 0 ? message : STR_NOT_DSI), WHITE, 250);
    }
}

static void changeView(View next)
{
    view = next;
    focus = 0;
}

static bool tick(void)
{
    if (frameCount - drawnFrame >= 12)
    {
        drawnFrame = frameCount;
        scanKeys();
        u32 keys = keysDown();
        if (keys & KEY_B)
            cancelRequested = true;
        if (keys & KEY_TOUCH)
        {
            touchPosition point;
            touchRead(&point);
            if (point.px >= 28 && point.px < 228 && point.py >= 144 && point.py < 176)
                cancelRequested = true;
        }
        drawTop();
        drawBottom();
        gfxPresent();
    }
    return !cancelRequested;
}

static void bootStep(const char *text)
{
    gfxTarget(SCREEN_TOP);
    gfxRect(0, 0, 256, 192, SKY);
    gfxText(12, 90, text, INK, 232);
    gfxTarget(SCREEN_BOTTOM);
    gfxRect(0, 0, 256, 192, SKY);
    gfxPresent();
}

static void setTab(int next);
static void restoreServices(void);

static void transfer(bool download)
{
    Game *game = current();
    if (!sdReady || (download && !game))
    {
        notify(STR_NO_SD);
        return;
    }
    downloading = download;
    cancelRequested = false;
    startFrame = frameCount;
    transferred = 0;
    transferTotal = download ? game->size : 0;
    snprintf(transferName, sizeof(transferName), "%s", download ? game->name : "");
    changeView(VIEW_BUSY);
    drawTop();
    drawBottom();
    gfxPresent();
    lastError = download ? syncDownload(game, tick) : syncStore(tick);
    storageLoadCatalog();
    freeBytes = storageFreeBytes();
    filter();
    beep(lastError == NET_OK ? 1320 : 220);
    changeView(download && lastError == NET_OK ? VIEW_DETAIL : VIEW_LIST);
    if (download && lastError == NET_OK)
    {
        setTab(0);
        for (int i = 0; i < visibleCount; i++)
            if (&games[visible[i]] == game)
                selected = i;
        scroll = selected < ROWS ? 0 : selected - ROWS + 1;
    }
    if (lastError == NET_OK)
        notify(download ? STR_DONE : STR_RELOADED);
    else if (lastError == NET_CANCELLED)
        notify(STR_CANCELLED);
    else
        changeView(VIEW_ERROR);
}

static void checkUpdate(bool manual)
{
    downloading = cancelRequested = false;
    changeView(VIEW_BUSY);
    NetError error = updateCheck(&update, tick);
    changeView(VIEW_LIST);
    if (error == NET_OK && update.build > APP_BUILD && APP_BUILD > 0)
        changeView(VIEW_UPDATE);
    else if (manual && error == NET_OK)
        notify(STR_UP_TO_DATE);
    else if (error != NET_OK)
        notify(errorText(error));
}

static void installUpdate(void)
{
    const char *target = updateTarget(selfPath);
    if (!target)
    {
        changeView(VIEW_LIST);
        notify(STR_NO_TARGET);
        return;
    }
    downloading = true;
    cancelRequested = false;
    startFrame = frameCount;
    transferred = 0;
    transferTotal = update.size;
    snprintf(transferName, sizeof(transferName), "GNShop");
    changeView(VIEW_BUSY);
    NetError error = updateInstall(&update, target, tick);
    changeView(VIEW_LIST);
    if (error != NET_OK)
    {
        notify(errorText(error));
        return;
    }
    libraryLaunch(target);
    restoreServices();
    notify(STR_LAUNCH_FAILED);
}

static void setTab(int next)
{
    tab = (next + 3) % 3;
    selected = scroll = 0;
    filter();
}

static void restoreServices(void)
{
    irqSet(IRQ_VBLANK, vblank);
    soundEnable();
}

static void play(const char *file)
{
    char path[160];
    snprintf(path, sizeof(path), ROMS_DIR "/%s", file);
    libraryLaunch(path);
    restoreServices();
    notify(STR_LAUNCH_FAILED);
}

static void launchTwilight(void)
{
    libraryLaunch(TWILIGHT_PATH);
    restoreServices();
    notify(STR_LAUNCH_FAILED);
}

static void openStore(void)
{
    changeView(VIEW_LIST);
    reload();
    scanKeys();
    if (sdReady && !(keysHeld() & KEY_B))
        transfer(false);
    if (view == VIEW_LIST && netOnline())
        checkUpdate(false);
}

static void run(Action action)
{
    beep(action <= ACT_TAB_UPDATES ? 880 : 660);
    switch (action)
    {
        case ACT_TAB_ALL:
        case ACT_TAB_INSTALLED:
        case ACT_TAB_UPDATES:
            setTab(action - ACT_TAB_ALL);
            break;
        case ACT_RELOAD:
            transfer(false);
            break;
        case ACT_LIBRARY:
            libraryScan();
            librarySelected = libraryScroll = 0;
            changeView(VIEW_LIBRARY);
            break;
        case ACT_STORE:
            openStore();
            break;
        case ACT_TWILIGHT:
            launchTwilight();
            break;
        case ACT_PLAY:
            if (current())
                play(current()->file);
            break;
        case ACT_CHECK:
            checkUpdate(true);
            break;
        case ACT_INSTALL:
            installUpdate();
            break;
        case ACT_RETRY:
            transfer(downloading);
            break;
        case ACT_SETTINGS:
            changeView(VIEW_SETTINGS);
            break;
        case ACT_PRIMARY:
            transfer(true);
            break;
        case ACT_DELETE:
            changeView(VIEW_CONFIRM);
            break;
        case ACT_BACK:
            if (view == VIEW_LIST || view == VIEW_LIBRARY)
            {
                netClose();
                changeView(VIEW_HOME);
            }
            else
                changeView(view == VIEW_CONFIRM ? VIEW_DETAIL : VIEW_LIST);
            break;
        case ACT_CONFIRM:
        {
            bool ok = storageDeleteGame(current());
            reload();
            notify(ok ? STR_DELETED : STR_WRITE_ERROR);
            changeView(VIEW_LIST);
            break;
        }
        case ACT_LANGUAGE:
        case ACT_SOUND:
            if (action == ACT_LANGUAGE)
                settings.language = (settings.language + 1) % LANG_COUNT;
            else
                settings.sound = !settings.sound;
            i18nSetLanguage(settings.language);
            if (!sdReady || !storageSaveSettings())
                notify(STR_WRITE_ERROR);
            break;
        case ACT_CLEAR:
            storageClearCache();
            notify(STR_CACHE_CLEARED);
            break;
    }
}

static void moveSelection(int step)
{
    if (!visibleCount)
        return;
    selected = (selected + step + visibleCount) % visibleCount;
    if (selected < scroll)
        scroll = selected;
    if (selected >= scroll + ROWS)
        scroll = selected - ROWS + 1;
}

static void tap(int x, int y)
{
    Button list[5];
    int count = buttons(list);
    for (int i = 0; i < count; i++)
        if (x >= list[i].x && x < list[i].x + list[i].width && y >= list[i].y && y < list[i].y + list[i].height)
        {
            run(list[i].action);
            return;
        }
    if (view == VIEW_LIBRARY && y >= 6 && y < 166 && libraryScroll + (y - 6) / 32 < libraryCount)
    {
        librarySelected = libraryScroll + (y - 6) / 32;
        play(library[librarySelected].file);
        return;
    }
    int index = scroll + (y - LIST_TOP) / ROW_HEIGHT;
    if (view == VIEW_LIST && x < 246 && y >= LIST_TOP && y < LIST_TOP + ROWS * ROW_HEIGHT && index < visibleCount)
    {
        selected = index;
        changeView(VIEW_DETAIL);
    }
}

int main(int argc, char **argv)
{
    touchPosition touch = { 0 };
    int startX = 0, startY = 0, startScroll = 0;
    bool dragging = false;

    selfPath = argc > 0 && argv ? argv[0] : NULL;
    defaultExceptionHandler();
    gfxInit();
    bootStep("1/3 SD");
    sdReady = storageInit();
    swiWaitForVBlank();
    scanKeys();
    if (sdReady && (keysHeld() & KEY_SELECT))
        launchTwilight();
    if (sdReady)
        storageLoadSettings();
    i18nSetLanguage(settings.language);
    bootStep("2/3 Audio");
    irqSet(IRQ_VBLANK, vblank);
    soundEnable();
    if (sdReady)
        storageLoadCatalog();
    keysSetRepeat(20, 5);
    changeView(VIEW_HOME);

    while (pmMainLoop())
    {
        drawTop();
        drawBottom();
        gfxPresent();
        if (messageFrames > 0)
            messageFrames--;

        scanKeys();
        u32 down = keysDown();
        u32 repeat = keysDownRepeat();

        if (keysHeld() & KEY_TOUCH)
        {
            touchRead(&touch);
            if (down & KEY_TOUCH)
            {
                startX = touch.px;
                startY = touch.py;
                startScroll = scroll;
                dragging = false;
            }
            else if (view == VIEW_LIST && startY >= LIST_TOP && (abs(touch.py - startY) > 6 || dragging))
            {
                dragging = true;
                int target = startX >= 244
                    ? (touch.py - LIST_TOP) * visibleCount / (ROWS * ROW_HEIGHT) - ROWS / 2
                    : startScroll + (startY - touch.py) / (ROW_HEIGHT / 2);
                int limit = visibleCount > ROWS ? visibleCount - ROWS : 0;
                scroll = target < 0 ? 0 : target > limit ? limit : target;
                if (selected < scroll)
                    selected = scroll;
                if (selected >= scroll + ROWS)
                    selected = scroll + ROWS - 1;
            }
            continue;
        }
        if (keysUp() & KEY_TOUCH)
        {
            if (!dragging)
                tap(touch.px, touch.py);
            continue;
        }

        if (view == VIEW_LIBRARY)
        {
            if (libraryCount && (repeat & (KEY_UP | KEY_DOWN)))
                librarySelected = (librarySelected + (repeat & KEY_UP ? libraryCount - 1 : 1)) % libraryCount;
            if (librarySelected < libraryScroll)
                libraryScroll = librarySelected;
            if (librarySelected >= libraryScroll + 5)
                libraryScroll = librarySelected - 4;
            if (down & KEY_B)
                run(ACT_BACK);
            else if ((down & KEY_A) && librarySelected < libraryCount)
                play(library[librarySelected].file);
        }
        else if (view == VIEW_LIST)
        {
            if (down & KEY_B)
                run(ACT_BACK);
            if (repeat & KEY_UP)
                moveSelection(-1);
            if (repeat & KEY_DOWN)
                moveSelection(1);
            if (down & KEY_L)
                setTab(tab - 1);
            if (down & KEY_R)
                setTab(tab + 1);
            if (down & KEY_Y)
                transfer(false);
            if (down & KEY_SELECT)
                changeView(VIEW_SETTINGS);
            if ((down & KEY_A) && current())
                changeView(VIEW_DETAIL);
        }
        else
        {
            Button list[5];
            int count = buttons(list);
            if (down & KEY_UP)
                focus = (focus + count - 1) % count;
            if (down & KEY_DOWN)
                focus = (focus + 1) % count;
            if (view == VIEW_HOME && (down & KEY_START))
                launchTwilight();
            if ((down & KEY_B) && view != VIEW_HOME)
                run(ACT_BACK);
            else if (down & KEY_A)
                run(list[focus].action);
        }
    }

    netShutdown();
    return 0;
}
