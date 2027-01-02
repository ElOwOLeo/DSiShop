#include <stdio.h>
#include <stdlib.h>

#include <nds.h>

#include <time.h>

#include "accent.h"
#include "activity.h"
#include "ambient.h"
#include "art.h"
#include "collection.h"
#include "d2d.h"
#include "effects.h"
#include "filters.h"
#include "gfx.h"
#include "gift.h"
#include "sfx.h"
#include "sources.h"
#include "i18n.h"
#include "keyboard.h"
#include "lan.h"
#include "maint.h"
#include "profile.h"
#include "queue.h"
#include "saver.h"
#include "library.h"
#include "storage.h"
#include "sync.h"
#include "wait.h"
#include "update.h"

typedef enum { VIEW_LIST, VIEW_DETAIL, VIEW_SETTINGS, VIEW_CONFIRM, VIEW_BUSY, VIEW_ERROR, VIEW_HOME, VIEW_LIBRARY, VIEW_UPDATE, VIEW_GIFT, VIEW_SHEET, VIEW_ERASE, VIEW_BATTERY, VIEW_UTILS, VIEW_SAVES, VIEW_SAVES_CONFIRM, VIEW_REPAIR, VIEW_ROLLBACK, VIEW_STORAGE, VIEW_RECEIVED, VIEW_SOURCES, VIEW_SOURCE_DELETE, VIEW_KEYBOARD, VIEW_QUEUE, VIEW_SUMMARY, VIEW_SYSTEM, VIEW_PROFILE, VIEW_SEND, VIEW_PEERS, VIEW_POWER } View;
typedef enum { ACT_TAB_ALL, ACT_TAB_INSTALLED, ACT_TAB_UPDATES, ACT_RELOAD, ACT_SETTINGS, ACT_PRIMARY, ACT_DELETE, ACT_BACK, ACT_CONFIRM, ACT_LANGUAGE, ACT_SOUND, ACT_CLEAR, ACT_RETRY, ACT_LIBRARY, ACT_STORE, ACT_TWILIGHT, ACT_PLAY, ACT_CHECK, ACT_INSTALL, ACT_SOUND_HUB, ACT_THEME, ACT_MUSIC, ACT_STYLE, ACT_ACCENT, ACT_REMOVE, ACT_KEEP_SAVE, ACT_ERASE_SAVE, ACT_FORCE, ACT_UTILS, ACT_SAVES, ACT_SAVE_BACKUP, ACT_SAVE_RESTORE, ACT_SAVE_DROP, ACT_SAVE_CONFIRM, ACT_VERIFY, ACT_REPAIR, ACT_ROLLBACK, ACT_ROLLBACK_CONFIRM, ACT_STORAGE, ACT_RECEIVE, ACT_PLAY_RECEIVED, ACT_PAGE_GENERAL, ACT_PAGE_SYSTEM, ACT_SOURCES, ACT_SOURCE_USE, ACT_SOURCE_EDIT, ACT_SOURCE_ADD, ACT_SOURCE_COPY, ACT_SOURCE_OFFICIAL, ACT_SOURCE_DELETE, ACT_SOURCE_ERASE, ACT_SEARCH, ACT_TAG, ACT_SORT, ACT_CLEAR_SEARCH, ACT_SHOT_PREVIOUS, ACT_SHOT_NEXT, ACT_FAVORITE, ACT_SHELF_FILTER, ACT_SHELF_SORT, ACT_SHELF_DETAILS, ACT_ENQUEUE, ACT_QUEUE_OPEN, ACT_QUEUE_START, ACT_QUEUE_EMPTY, ACT_UPDATE_ALL, ACT_GIFTS, ACT_GIFT_NEXT, ACT_SYSTEM, ACT_REFRESH, ACT_PROFILE, ACT_RENAME, ACT_SEND, ACT_SEND_PICK, ACT_SEARCH_PEERS, ACT_MANUAL_PEER, ACT_PEER_0, ACT_PEER_1, ACT_PEER_2, ACT_PEER_3, ACT_POWER, ACT_SHUTDOWN, ACT_RESTART, ACT_MUTE, ACT_PAGE_SCREEN, ACT_SAVER_DELAY, ACT_SAVER_STYLE, ACT_BIRTHDAY } Action;

typedef struct {
    int x, y, width, height;
    const char *label;
    u16 color;
    Action action;
} Button;

#define ROW_HEIGHT 36
#define ROWS 4
#define LIST_TOP 28
#define LOW_BATTERY_LEVEL 3
#define MAX_BUTTONS 12
#define SOURCE_ROWS 4
#define SOURCE_ROW_HEIGHT 25
#define PICK_ROWS 6
#define PICK_ROW_HEIGHT 22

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
static StringId busyTitle;
static bool receiving, canRollback;
static int toolGame = -1;
static char toolFile[64], lanText[32];
static View toolReturn;
static Action saveChoice;
static SavePaths saves;
static Usage usage;
static LanFile received;
static int settingsPage, sourceSelected, sourceScroll, editIndex, direction = 1;
static bool editingUrl, swallowInput;
static char editName[SOURCE_NAME_SIZE], editUrl[SOURCE_URL_SIZE];

static void notify(StringId id)
{
    message = id;
    messageFrames = 90;
}

static void vblank(void)
{
    frameCount++;
}

static Game *current(void)
{
    return selected < visibleCount ? &games[visible[selected]] : NULL;
}

static int librarySelected, libraryScroll;
static int shelf[MAX_LIBRARY], shelfCount;
static char searchQuery[32], tagFilter[TAG_SIZE];
typedef enum { INPUT_SOURCE, INPUT_SEARCH, INPUT_NAME, INPUT_PEER, INPUT_BIRTHDAY } InputPurpose;

static InputPurpose purpose;
static bool queueRunning, queueAborted, checkingUpdate, updateAvailable, updateChecked;
static int homeInstalled, homeUpdates;
static char homeNewest[64];
static View powerReturn;
static bool saverActive, powerPending, storeScene;
static unsigned lastInput, powerArmed;
static int queuePosition, queueScroll, giftCursor = -1;
static SystemInfo systemInfo;
static View rollbackReturn;
static Offer offers[MAX_OFFERS];
static int offerCount, offerSelected, offerScroll, peerCount;
static Peer peers[MAX_PEERS];
static uint8_t offerHash[32];
static int shotIndex;
static u16 shotPixels[128 * 96];
static void filter(void);
static void rescan(void);
static void checkCollection(void);
static LibraryEntry *entryAt(int index);
static void filter(void)
{
    visibleCount = filtersStore(visible, tab, searchQuery, tagFilter, settings.storeSort);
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

static int sheetScroll, sheetGame = -1, pillX = 2, listPixels, libraryPixels;
static char sheetFile[64];
static View sheetReturn;
static int shownFps, renderedFrames;
static unsigned fpsStart;
static bool showFps, batteryAccepted;
static View batteryReturn;
static Action pendingAction;
static View settingsReturn = VIEW_LIST;
static int animation;

static void picture(int x, int y, int width, int height, const u16 *pixels)
{
    if (pixels)
    {
        gfxImage(x, y, width, height, pixels);
        return;
    }
    gfxRound(x, y, width, height, SHADOW);
    gfxRound(x + width / 2 - 8, y + height / 2 - 8, 16, 16, CYAN);
    gfxText(x + width / 2 - 3, y + height / 2 - 5, "?", WHITE, 12);
}

static u16 pulse(void)
{
    int wave = frameCount % 64;
    wave = wave < 32 ? wave : 63 - wave;
    return COLOR(0, 130 + wave * 3, 220);
}

static int glide(int value, int target)
{
    int step = (target - value) / 3;
    return value + (step ? step : (target > value) - (target < value));
}

static const Game *gameForFile(const char *file)
{
    for (int i = 0; i < gameCount; i++)
        if (!strcasecmp(games[i].file, file))
            return &games[i];
    return NULL;
}

static bool batteryLow(void)
{
    unsigned state = pmGetBatteryState();
    return PM_BATT_LEVEL(state) <= LOW_BATTERY_LEVEL && !(state & PM_BATT_CHARGING);
}

static void drawBar(void)
{
    char text[16];
    static unsigned refreshed, battery;
    static struct tm clock, *local;
    if (!local || frameCount - refreshed > 60)
    {
        time_t now = time(NULL);
        refreshed = frameCount;
        battery = pmGetBatteryState();
        if (localtime(&now))
        {
            clock = *localtime(&now);
            local = &clock;
        }
    }
    int level = PM_BATT_LEVEL(battery);
    gfxOffset(0);
    gfxBackground(frameCount);
    gfxRect(0, 0, 256, 19, CYAN);
    gfxRect(0, 19, 256, 1, theme->accent);
    gfxLogo(6, 4, frameCount);
    if (local)
    {
        snprintf(text, sizeof(text), "%02d", local->tm_hour % 24);
        gfxText(198, 5, text, WHITE, 14);
        if (frameCount / 60 & 1)
            gfxText(211, 5, ":", WHITE, 4);
        snprintf(text, sizeof(text), "%02d", local->tm_min % 60);
        gfxText(216, 5, text, WHITE, 14);
    }
    gfxRect(54, 8, 3, 5, WHITE);
    gfxRect(57, 6, 2, 9, WHITE);
    for (int i = 0; i < 3; i++)
    {
        int height = sfxAudible() ? 3 + (abs(sinLerp((frameCount * (700 + i * 260)) & 32767)) * 7 >> 12) : 2;
        gfxRect(62 + i * 4, 15 - height, 2, height, WHITE);
    }
    if (activityActive() && (frameCount & 4))
        gfxRect(80, 8, 5, 5, AMBER);
    bool alarm = view == VIEW_BATTERY && (frameCount & 16);
    u16 frame = alarm ? CORAL : WHITE;
    gfxRect(232, 6, 18, 9, frame);
    gfxRect(250, 8, 2, 5, frame);
    gfxRect(233, 7, 16, 7, CYAN);
    gfxRect(234, 8, level > 15 ? 14 : level * 14 / 15, 5, battery & PM_BATT_CHARGING ? AMBER : level <= LOW_BATTERY_LEVEL ? CORAL : WHITE);
    if ((battery & PM_BATT_CHARGING) && (frameCount / 20 & 1))
    {
        gfxRect(241, 7, 3, 3, WHITE);
        gfxRect(238, 10, 6, 1, WHITE);
        gfxRect(239, 11, 3, 3, WHITE);
    }
    if (showFps)
    {
        snprintf(text, sizeof(text), "%d fps", shownFps);
        gfxText(128, 5, text, WHITE, 48);
    }
    if (netOnline())
        for (int i = 0; i < 3; i++)
            gfxRect(180 + i * 5, 12 - i * 3, 3, 3 + i * 3, WHITE);
    if (checkingUpdate)
        for (int i = 0; i < 3; i++)
            gfxRect(166 + i * 4, (frameCount / 8 % 3) == (unsigned)i ? 7 : 10, 2, 2, WHITE);
    else if (updateAvailable && !showFps)
    {
        gfxRound(118, 3, 54, 13, AMBER);
        gfxText(122, 4, tr(STR_UPDATE_PILL), WHITE, 48);
    }
}

static void feature(const Game *game, const char *title, const char *file, bool last)
{
    char text[64];
    gfxCard(6, 26, 244, 160, CARD);
    picture(12, 32, 128, 96, game ? artCover(game->id) : NULL);
    if (!game)
        picture(60, 64, 32, 32, artIcon(NULL, file));
    int line = gfxWrap(146, 32, title, INK, 99, 3);
    gfxWrap(147, 32, title, INK, 99, 3);
    if (game)
    {
        gfxText(146, 36 + line * 11, game->author, GRAY, 100);
        snprintf(text, sizeof(text), "v%s", game->version);
        gfxText(146, 47 + line * 11, text, BLUE, 100);
    }
    if (last)
    {
        gfxRound(144, 112, gfxTextWidth(tr(STR_LAST_PLAYED)) + 8, 14, theme->accent);
        gfxText(148, 114, tr(STR_LAST_PLAYED), WHITE, 96);
    }
    gfxWrap(12, 134, game ? game->description : file, INK, 232, view == VIEW_HOME ? 2 : 4);
}

static void refreshHome(void)
{
    const char *newestDate = "";
    homeInstalled = homeUpdates = 0;
    homeNewest[0] = '\0';
    for (int i = 0; i < gameCount; i++)
    {
        homeInstalled += games[i].state != GAME_NOT_INSTALLED;
        homeUpdates += games[i].state == GAME_UPDATE;
        if (games[i].addedDate[0] && strcmp(games[i].addedDate, newestDate) > 0)
        {
            newestDate = games[i].addedDate;
            snprintf(homeNewest, sizeof(homeNewest), "%s", games[i].name);
        }
    }
    freeBytes = storageFreeBytes();
}

static void drawHomeSummary(int y)
{
    char line[96], space[24];
    formatSize(space, sizeof(space), freeBytes);
    snprintf(line, sizeof(line), "%s %s  -  %s %d", tr(STR_FREE), space, tr(STR_INSTALLED_COUNT), homeInstalled);
    gfxText(12, y, line, GRAY, 232);
    snprintf(line, sizeof(line), "%s %d", tr(STR_PENDING_UPDATES), homeUpdates);
    gfxText(12, y + 12, line, homeUpdates ? AMBER : GRAY, 92);
    if (homeNewest[0])
    {
        snprintf(line, sizeof(line), "%s %s", tr(STR_NEWEST), homeNewest);
        gfxText(108, y + 12, line, BLUE, 136);
    }
}

static LibraryEntry *entryAt(int index)
{
    return &library[shelf[index]];
}

static void arrange(void)
{
    shelfCount = filtersShelf(shelf, settings.shelfFilter, settings.shelfSort);
    if (librarySelected >= shelfCount)
        librarySelected = shelfCount ? shelfCount - 1 : 0;
    if (libraryScroll > librarySelected)
        libraryScroll = librarySelected;
}

static void rescan(void)
{
    libraryScan();
    arrange();
    checkCollection();
}

static void drawStar(int x, int y, u16 color)
{
    gfxRect(x + 3, y, 2, 3, color);
    gfxRect(x, y + 3, 8, 2, color);
    gfxRect(x + 2, y + 5, 4, 1, color);
    gfxRect(x + 1, y + 6, 2, 2, color);
    gfxRect(x + 5, y + 6, 2, 2, color);
}

static void drawChips(int x, int y, const char *tags)
{
    char tag[TAG_SIZE];
    while (filtersNextTag(&tags, tag))
    {
        int width = gfxTextWidth(tag) + 8;
        if (x + width > 250)
            return;
        gfxRound(x, y, width, 12, theme->muted);
        gfxText(x + 4, y + 1, tag, WHITE, width);
        x += width + 3;
    }
}

static bool festiveToday(void)
{
    const Ambient *now = ambientNow();
    return (now->month == 1 && now->day == 1) || profileBirthdayIs(now->month, now->day);
}

static void applyTheme(void)
{
    const Ambient *now = ambientNow();
    gfxTheme(settings.themeMode, now->night, settings.accent);
    gfxScene(now->phase, now->minutes, festiveToday());
    settings.dark = gfxThemeIsDark();
}

static StringId themeName(void)
{
    static const StringId names[THEME_COUNT] = { STR_LIGHT, STR_DARK, STR_THEME_AUTO, STR_THEME_EMERALD, STR_THEME_SUNSET, STR_THEME_PURPLE };
    return names[settings.themeMode];
}

static int slide(void)
{
    return direction * (animation * animation / 5);
}

static void clockText(char *out, size_t size, uint32_t seconds)
{
    snprintf(out, size, "%luh %02lum", (unsigned long)(seconds / 3600), (unsigned long)(seconds / 60 % 60));
}

static void drawTop(void)
{
    gfxTarget(SCREEN_TOP);
    drawBar();
    gfxOffset(slide());
    if (view == VIEW_HOME || view == VIEW_LIBRARY)
    {
        int index = view == VIEW_HOME ? 0 : librarySelected;
        const LibraryEntry *shown = view == VIEW_HOME ? library : entryAt(index);
        if (index < (view == VIEW_HOME ? libraryCount : shelfCount) && (view == VIEW_LIBRARY || library[0].lastPlayed))
        {
            feature(gameForFile(shown->file), shown->title, shown->file, shown->lastPlayed);
            if (view == VIEW_HOME)
                drawHomeSummary(160);
        }
        else if (view == VIEW_HOME)
        {
            gfxCard(6, 26, 244, 160, CARD);
            gfxBold(12, 44, tr(STR_SUMMARY), INK, 232);
            drawHomeSummary(76);
        }
        if (view == VIEW_HOME && festiveToday())
        {
            char greeting[64];
            snprintf(greeting, sizeof(greeting), "%s %s!", tr(profileBirthdayIs(ambientNow()->month, ambientNow()->day) ? STR_HAPPY_BIRTHDAY : STR_HAPPY_YEAR), profileName());
            int width = gfxTextWidth(greeting) + 16;
            gfxRound(128 - width / 2, 20, width, 13, AMBER);
            gfxText(136 - width / 2, 21, greeting, WHITE, width);
        }
        return;
    }
    char text[64], size[24];
    Game *game = current();
    gfxOffset(slide());
    if (!game)
        return;
    gfxCard(6, 26, 244, 160, CARD);
    bool showShot = view == VIEW_DETAIL && shotIndex && shotIndex <= game->shotCount;
    picture(12, 32, 128, 96, showShot ? shotPixels : artCover(game->id));
    if (view == VIEW_DETAIL && game->shotCount)
    {
        snprintf(text, sizeof(text), "L/R  %d/%d", shotIndex + 1, game->shotCount + 1);
        gfxText(146, 100, text, GRAY, 100);
    }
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
    if (view == VIEW_DETAIL || view == VIEW_SHEET)
        gfxRect(12, 28, 232, 3, accentFromCover(game->coverHash, artCover(game->id), settings.dark, theme->accent));
    if (view == VIEW_DETAIL && game->state == GAME_UPDATE && game->changelog[0])
        gfxWrap(12, 130, game->changelog, BLUE, 232, 5);
    else
        gfxWrap(12, 134, game->description, INK, 232, view == VIEW_LIST ? 3 : 4);
    if (view == VIEW_LIST)
    {
        char space[24];
        formatSize(space, sizeof(space), freeBytes);
        snprintf(text, sizeof(text), "%s %s", tr(STR_FREE), space);
        gfxText(12, 171, text, GRAY, 108);
        if (sourcesActive())
            gfxText(128, 171, sourcesGet(sourcesActive())->name, AMBER, 118);
    }
}

static StringId themeName(void);
static void applyTheme(void);

static int buttons(Button *out)
{
    Game *game = current();
    int count = 0;
    if (view == VIEW_LIST)
    {
        out[count++] = (Button){ 2, 3, 62, 20, tr(STR_TAB_ALL), tab == 0 ? BLUE : GRAY, ACT_TAB_ALL };
        out[count++] = (Button){ 67, 3, 74, 20, tr(STR_TAB_INSTALLED), tab == 1 ? BLUE : GRAY, ACT_TAB_INSTALLED };
        out[count++] = (Button){ 144, 3, 56, 20, tr(STR_TAB_UPDATES), tab == 2 ? BLUE : GRAY, ACT_TAB_UPDATES };
        out[count++] = (Button){ 205, 3, 22, 20, "", theme->twilight, ACT_RELOAD };
        out[count++] = (Button){ 231, 3, 22, 20, "", theme->twilight, ACT_SETTINGS };
        static const StringId orders[STORE_SORT_COUNT] = { STR_SORT_NAME, STR_SORT_RECENT, STR_SORT_SIZE, STR_SORT_UPDATES };
        static char queued[12];
        static char query[12];
        snprintf(query, sizeof(query), "%.9s", searchQuery[0] ? searchQuery : tr(STR_SEARCH));
        int waiting = queueCount();
        int width = waiting ? 56 : 70;
        snprintf(queued, sizeof(queued), "(%d)", waiting);
        out[count++] = (Button){ 2, 173, width, 18, query, searchQuery[0] ? BLUE : theme->muted, ACT_SEARCH };
        if (tab == 2)
            out[count++] = (Button){ width + 5, 173, waiting ? 130 : 150, 18, tr(STR_UPDATE_ALL), GREEN, ACT_UPDATE_ALL };
        else
        {
            out[count++] = (Button){ width + 5, 173, width, 18, tagFilter[0] ? tagFilter : tr(STR_TAGS), tagFilter[0] ? BLUE : theme->muted, ACT_TAG };
            out[count++] = (Button){ width * 2 + 8, 173, width, 18, tr(orders[settings.storeSort]), theme->muted, ACT_SORT };
        }
        if (waiting)
            out[count++] = (Button){ 191, 173, 35, 18, queued, AMBER, ACT_QUEUE_OPEN };
        if (searchQuery[0] || tagFilter[0])
            out[count++] = (Button){ 229, 173, 24, 18, "x", CORAL, ACT_CLEAR_SEARCH };
    }
    else if (view == VIEW_DETAIL && game)
    {
        int y = 50;
        if (game->state != GAME_NOT_INSTALLED)
            out[count++] = (Button){ 28, y, 200, 24, tr(STR_PLAY), GREEN, ACT_PLAY }, y += 27;
        if (game->state != GAME_INSTALLED)
        {
            out[count++] = (Button){ 28, y, 134, 24, tr(game->state == GAME_UPDATE ? STR_DO_UPDATE : STR_DOWNLOAD), BLUE, ACT_PRIMARY };
            out[count++] = (Button){ 166, y, 62, 24, tr(STR_ENQUEUE), AMBER, ACT_ENQUEUE };
            y += 27;
        }
        if (game->state != GAME_NOT_INSTALLED)
        {
            bool verifiable = game->state == GAME_INSTALLED;
            out[count++] = (Button){ 28, y, verifiable ? 98 : 200, 24, tr(STR_MANAGE_SAVE), AMBER, ACT_SAVES };
            if (verifiable)
                out[count++] = (Button){ 130, y, 98, 24, tr(STR_VERIFY), BLUE, ACT_VERIFY };
            y += 27;
            out[count++] = (Button){ 28, y, 200, 24, tr(STR_DELETE), CORAL, ACT_DELETE }, y += 27;
        }
        out[count++] = (Button){ 28, y, 200, 24, tr(STR_BACK), GRAY, ACT_BACK };
        if (game->shotCount)
        {
            out[count++] = (Button){ 3, 104, 20, 30, "<", theme->muted, ACT_SHOT_PREVIOUS };
            out[count++] = (Button){ 233, 104, 20, 30, ">", theme->muted, ACT_SHOT_NEXT };
        }
    }
    else if (view == VIEW_LIBRARY)
    {
        static const StringId filterNames[SHELF_COUNT] = { STR_TAB_ALL, STR_FAVORITES, STR_FROM_STORE, STR_OTHERS };
        static const StringId sortNames[SHELF_SORT_COUNT] = { STR_SORT_PLAYED, STR_SORT_NAME, STR_SORT_SIZE };
        out[count++] = (Button){ 2, 173, 62, 18, tr(filterNames[settings.shelfFilter]), BLUE, ACT_SHELF_FILTER };
        out[count++] = (Button){ 66, 173, 62, 18, tr(sortNames[settings.shelfSort]), theme->muted, ACT_SHELF_SORT };
        out[count++] = (Button){ 130, 173, 62, 18, tr(STR_DETAILS), theme->muted, ACT_SHELF_DETAILS };
        out[count++] = (Button){ 194, 173, 60, 18, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_HOME)
    {
        out[count++] = (Button){ 12, 10, 112, 100, "", GREEN, ACT_LIBRARY };
        out[count++] = (Button){ 132, 10, 112, 100, "", BLUE, ACT_STORE };
        out[count++] = (Button){ 12, 116, 232, 34, "TWiLight Menu++", theme->twilight, ACT_TWILIGHT };
        out[count++] = (Button){ 12, 156, 76, 28, tr(STR_SFX_OFF + settings.sound), theme->muted, ACT_SOUND_HUB };
        out[count++] = (Button){ 92, 156, 68, 28, tr(themeName()), theme->muted, ACT_THEME };
        out[count++] = (Button){ 164, 156, 54, 28, tr(STR_SETTINGS), theme->muted, ACT_SETTINGS };
        out[count++] = (Button){ 222, 156, 24, 28, "", CORAL, ACT_POWER };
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
        out[count++] = (Button){ 4, 3, 80, 20, tr(STR_GENERAL), settingsPage == 0 ? BLUE : GRAY, ACT_PAGE_GENERAL };
        out[count++] = (Button){ 88, 3, 80, 20, tr(STR_SCREEN_TAB), settingsPage == 1 ? BLUE : GRAY, ACT_PAGE_SCREEN };
        out[count++] = (Button){ 172, 3, 80, 20, tr(STR_SYSTEM_SHORT), settingsPage == 2 ? BLUE : GRAY, ACT_PAGE_SYSTEM };
        if (settingsPage == 0)
        {
            out[count++] = (Button){ 12, 30, 112, 30, language, BLUE, ACT_LANGUAGE };
            out[count++] = (Button){ 132, 30, 112, 30, tr(STR_SFX_OFF + settings.sound), BLUE, ACT_SOUND };
            out[count++] = (Button){ 12, 68, 112, 30, tr(STR_MUSIC_OFF + settings.music), BLUE, ACT_MUSIC };
            out[count++] = (Button){ 132, 68, 112, 30, tr(settings.mute ? STR_UNMUTE : STR_MUTE), settings.mute ? CORAL : BLUE, ACT_MUTE };
            out[count++] = (Button){ 12, 106, 232, 30, tr(STR_PROFILE), GREEN, ACT_PROFILE };
        }
        else if (settingsPage == 1)
        {
            static const StringId delays[4] = { STR_SAVER_OFF, STR_SAVER_1, STR_SAVER_2, STR_SAVER_5 };
            static const StringId styles[SAVER_STYLES] = { STR_STYLE_BLACK, STR_STYLE_STARS, STR_STYLE_ICONS };
            out[count++] = (Button){ 12, 30, 112, 30, tr(themeName()), theme->muted, ACT_THEME };
            out[count++] = (Button){ 132, 30, 112, 30, tr(STR_ACCENT), theme->accent, ACT_ACCENT };
            out[count++] = (Button){ 12, 68, 232, 30, tr(settings.carousel ? STR_VIEW_AS_CAROUSEL : STR_VIEW_AS_LIST), BLUE, ACT_STYLE };
            out[count++] = (Button){ 12, 106, 112, 30, tr(delays[settings.saverDelay]), BLUE, ACT_SAVER_DELAY };
            out[count++] = (Button){ 132, 106, 112, 30, tr(styles[settings.saverStyle]), BLUE, ACT_SAVER_STYLE };
        }
        else
        {
            out[count++] = (Button){ 12, 30, 112, 30, tr(STR_SOURCES), GREEN, ACT_SOURCES };
            out[count++] = (Button){ 132, 30, 112, 30, tr(STR_DIAGNOSTICS), BLUE, ACT_SYSTEM };
            out[count++] = (Button){ 12, 68, 112, 30, tr(STR_UTILITIES), BLUE, ACT_UTILS };
            out[count++] = (Button){ 132, 68, 112, 30, tr(STR_CLEAR_CACHE), AMBER, ACT_CLEAR };
            out[count++] = (Button){ 12, 106, 232, 30, tr(STR_CHECK_UPDATE), GREEN, ACT_CHECK };
        }
        out[count++] = (Button){ 12, 167, 232, 24, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_POWER)
    {
        out[count++] = (Button){ 12, 28, 232, 34, tr(STR_SHUTDOWN), CORAL, ACT_SHUTDOWN };
        out[count++] = (Button){ 12, 68, 232, 34, tr(STR_RESTART), AMBER, ACT_RESTART };
        out[count++] = (Button){ 12, 108, 232, 34, tr(settings.mute ? STR_UNMUTE : STR_MUTE), BLUE, ACT_MUTE };
        out[count++] = (Button){ 12, 148, 232, 34, tr(STR_CANCEL), GRAY, ACT_BACK };
    }
    else if (view == VIEW_SOURCES)
    {
        out[count++] = (Button){ 4, 122, 80, 22, tr(STR_USE), GREEN, ACT_SOURCE_USE };
        if (sourceSelected)
        {
            out[count++] = (Button){ 88, 122, 80, 22, tr(STR_EDIT), BLUE, ACT_SOURCE_EDIT };
            out[count++] = (Button){ 172, 122, 80, 22, tr(STR_DELETE), CORAL, ACT_SOURCE_DELETE };
        }
        out[count++] = (Button){ 4, 147, 122, 22, tr(STR_ADD), BLUE, ACT_SOURCE_ADD };
        out[count++] = (Button){ 130, 147, 122, 22, tr(STR_COPY_OFFICIAL), BLUE, ACT_SOURCE_COPY };
        out[count++] = (Button){ 4, 172, 122, 19, tr(STR_USE_OFFICIAL), AMBER, ACT_SOURCE_OFFICIAL };
        out[count++] = (Button){ 130, 172, 122, 19, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_SOURCE_DELETE)
    {
        out[count++] = (Button){ 28, 102, 200, 32, tr(STR_CANCEL), GRAY, ACT_BACK };
        out[count++] = (Button){ 28, 144, 200, 32, tr(STR_DELETE), CORAL, ACT_SOURCE_ERASE };
    }
    else if (view == VIEW_UPDATE)
    {
        out[count++] = (Button){ 28, 102, 200, 32, tr(STR_UPDATE_NOW), BLUE, ACT_INSTALL };
        out[count++] = (Button){ 28, 144, 200, 32, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_BUSY && queueRunning)
    {
        out[count++] = (Button){ 28, 144, 96, 32, tr(STR_SKIP), AMBER, ACT_BACK };
        out[count++] = (Button){ 132, 144, 96, 32, tr(STR_CANCEL_ALL), CORAL, ACT_BACK };
    }
    else if (view == VIEW_BUSY)
        out[count++] = (Button){ 28, 144, 200, 32, tr(STR_CANCEL), CORAL, ACT_BACK };
    else if (view == VIEW_QUEUE)
    {
        out[count++] = (Button){ 28, 138, 200, 24, tr(STR_START), GREEN, ACT_QUEUE_START };
        out[count++] = (Button){ 28, 167, 96, 24, tr(STR_EMPTY_QUEUE), CORAL, ACT_QUEUE_EMPTY };
        out[count++] = (Button){ 132, 167, 96, 24, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_SUMMARY)
    {
        if (queueTally(QUEUE_DONE))
            out[count++] = (Button){ 28, 134, 200, 26, tr(STR_OPEN_GIFTS), GREEN, ACT_GIFTS };
        out[count++] = (Button){ 28, 164, 200, 26, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_SYSTEM)
    {
        if (systemInfo.hasBackup)
            out[count++] = (Button){ 12, 140, 232, 24, tr(STR_ROLLBACK), AMBER, ACT_ROLLBACK };
        out[count++] = (Button){ 12, 167, 112, 24, tr(STR_REFRESH), BLUE, ACT_REFRESH };
        out[count++] = (Button){ 132, 167, 112, 24, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_PROFILE)
    {
        out[count++] = (Button){ 4, 167, 80, 24, tr(STR_RENAME_SHORT), BLUE, ACT_RENAME };
        out[count++] = (Button){ 88, 167, 80, 24, tr(STR_BIRTHDAY), BLUE, ACT_BIRTHDAY };
        out[count++] = (Button){ 172, 167, 80, 24, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_SEND)
    {
        if (offerCount)
            out[count++] = (Button){ 12, 164, 112, 26, tr(STR_SEND), GREEN, ACT_SEND_PICK };
        out[count++] = (Button){ 132, 164, 112, 26, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_PEERS)
    {
        static char labels[MAX_PEERS][48];
        for (int i = 0; i < peerCount; i++)
        {
            snprintf(labels[i], sizeof(labels[i]), "%s  %s", peers[i].name, peers[i].address);
            out[count++] = (Button){ 12, 30 + i * 26, 232, 22, labels[i], GREEN, ACT_PEER_0 + i };
        }
        out[count++] = (Button){ 12, 140, 112, 24, tr(STR_SEARCH_AGAIN), BLUE, ACT_SEARCH_PEERS };
        out[count++] = (Button){ 132, 140, 112, 24, tr(STR_MANUAL_IP), AMBER, ACT_MANUAL_PEER };
        out[count++] = (Button){ 12, 167, 232, 24, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_BATTERY)
    {
        out[count++] = (Button){ 28, 102, 200, 32, tr(STR_CANCEL), GRAY, ACT_BACK };
        out[count++] = (Button){ 28, 144, 200, 32, tr(STR_CONTINUE), AMBER, ACT_FORCE };
    }
    else if (view == VIEW_GIFT && giftRevealed())
    {
        out[count++] = (Button){ 28, 100, 200, 28, tr(STR_PLAY_NOW), GREEN, ACT_PLAY };
        if (queueNextDone(giftCursor) >= 0)
            out[count++] = (Button){ 28, 131, 200, 28, tr(STR_NEXT_GIFT), AMBER, ACT_GIFT_NEXT };
        out[count++] = (Button){ 28, 162, 200, 28, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_SHEET)
    {
        bool installed = sheetFile[0] != '\0';
        if (installed)
            out[count++] = (Button){ 228, 3, 25, 20, "", collectionFavorite(sheetFile) ? AMBER : theme->muted, ACT_FAVORITE };
        out[count++] = (Button){ 4, 160, installed ? 59 : 248, 28, tr(STR_BACK), GRAY, ACT_BACK };
        if (installed)
        {
            out[count++] = (Button){ 67, 160, 59, 28, tr(STR_MANAGE_SAVE), AMBER, ACT_SAVES };
            if (sheetGame >= 0 && games[sheetGame].state == GAME_INSTALLED)
                out[count++] = (Button){ 130, 160, 59, 28, tr(STR_VERIFY), BLUE, ACT_VERIFY };
            out[count++] = (Button){ 193, 160, 59, 28, tr(STR_DELETE), CORAL, ACT_REMOVE };
        }
    }
    else if (view == VIEW_ERASE)
    {
        out[count++] = (Button){ 28, 60, 200, 30, tr(STR_CANCEL), GRAY, ACT_BACK };
        out[count++] = (Button){ 28, 100, 200, 30, tr(STR_KEEP_SAVE), AMBER, ACT_KEEP_SAVE };
        out[count++] = (Button){ 28, 140, 200, 30, tr(STR_ERASE_SAVE), CORAL, ACT_ERASE_SAVE };
    }
    else if (view == VIEW_UTILS)
    {
        out[count++] = (Button){ 28, 34, 200, 28, tr(STR_LAN), GREEN, ACT_RECEIVE };
        out[count++] = (Button){ 28, 66, 200, 28, tr(STR_SEND), GREEN, ACT_SEND };
        out[count++] = (Button){ 28, 98, 200, 28, tr(STR_STORAGE), BLUE, ACT_STORAGE };
        if (canRollback)
            out[count++] = (Button){ 28, 130, 200, 28, tr(STR_ROLLBACK), AMBER, ACT_ROLLBACK };
        out[count++] = (Button){ 28, 162, 200, 28, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_SAVES)
    {
        if (saves.hasSave)
            out[count++] = (Button){ 28, 76, 200, 26, tr(STR_BACKUP), GREEN, ACT_SAVE_BACKUP };
        if (saves.hasBackup)
        {
            out[count++] = (Button){ 28, 106, 200, 26, tr(STR_RESTORE), AMBER, ACT_SAVE_RESTORE };
            out[count++] = (Button){ 28, 136, 200, 26, tr(STR_DROP_BACKUP), CORAL, ACT_SAVE_DROP };
        }
        out[count++] = (Button){ 28, 166, 200, 24, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_SAVES_CONFIRM || view == VIEW_ROLLBACK || view == VIEW_REPAIR)
    {
        Action accept = view == VIEW_ROLLBACK ? ACT_ROLLBACK_CONFIRM : view == VIEW_REPAIR ? ACT_REPAIR : ACT_SAVE_CONFIRM;
        out[count++] = (Button){ 28, 102, 200, 32, tr(STR_CANCEL), GRAY, ACT_BACK };
        out[count++] = (Button){ 28, 144, 200, 32, tr(view == VIEW_REPAIR ? STR_REPAIR : STR_CONTINUE), AMBER, accept };
    }
    else if (view == VIEW_STORAGE)
    {
        out[count++] = (Button){ 28, 118, 200, 30, tr(STR_CLEAR_IMAGES), AMBER, ACT_CLEAR };
        out[count++] = (Button){ 28, 156, 200, 30, tr(STR_BACK), GRAY, ACT_BACK };
    }
    else if (view == VIEW_RECEIVED)
    {
        if (received.isRom)
            out[count++] = (Button){ 28, 102, 200, 32, tr(STR_PLAY_NOW), GREEN, ACT_PLAY_RECEIVED };
        out[count++] = (Button){ 28, 144, 200, 32, tr(STR_BACK), GRAY, ACT_BACK };
    }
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

static const Game *gameById(const char *id)
{
    for (int i = 0; i < gameCount; i++)
        if (!strcmp(games[i].id, id))
            return &games[i];
    return NULL;
}

static void checkCollection(void)
{
    bool complete = gameCount > 0;
    for (int i = 0; i < gameCount; i++)
        complete = complete && games[i].state != GAME_NOT_INSTALLED;
    if (libraryCount >= 5)
        profileUnlock(ACH_SHELF);
    if (complete)
        profileUnlock(ACH_COMPLETE);
}

static void drawProgress(void)
{
    gfxText(12, 12, tr(busyTitle), INK, 190);
    if (queueRunning)
    {
        char counter[16];
        snprintf(counter, sizeof(counter), "%d / %d", queuePosition + 1, queueCount());
        gfxBold(244 - gfxTextWidth(counter), 12, counter, BLUE, 60);
    }
    if (!transferTotal)
    {
        if (receiving && lanText[0])
        {
            gfxBold(12, 86, lanText, INK, 232);
            gfxText(12, 102, tr(STR_LAN_WAIT), GRAY, 232);
        }
        return;
    }
    char text[80], done[24], total[24];
    unsigned percent = (uint64_t)transferred * 100 / transferTotal;
    unsigned frames = frameCount - (receiving ? received.started : startFrame);
    gfxWrap(12, 30, receiving ? received.name : transferName, INK, 232, 2);
    gfxRect(12, 62, 232, 16, SHADOW);
    gfxRect(12, 62, percent * 232 / 100, 16, BLUE);
    formatSize(done, sizeof(done), transferred);
    formatSize(total, sizeof(total), transferTotal);
    snprintf(text, sizeof(text), "%u%%  %s / %s", percent, done, total);
    gfxText(12, 86, text, INK, 232);
    snprintf(text, sizeof(text), "%u KB/s", frames ? (unsigned)((uint64_t)transferred * 60 / frames / 1024) : 0);
    gfxText(12, 100, text, GRAY, 232);
}

static void drawIcon(const Button *button)
{
    int x = button->x, y = button->y;
    if (button->action == ACT_RELOAD)
    {
        gfxRound(x + 5, y + 4, 12, 12, WHITE);
        gfxRound(x + 8, y + 7, 6, 6, button->color);
        gfxRect(x + 13, y + 4, 6, 5, button->color);
        gfxRect(x + 14, y + 7, 4, 3, WHITE);
    }
    else if (button->action == ACT_FAVORITE)
        drawStar(x + 9, y + 5, WHITE);
    else if (button->action == ACT_POWER)
    {
        gfxRect(x + 11, y + 6, 2, 8, WHITE);
        gfxRect(x + 6, y + 10, 2, 9, WHITE);
        gfxRect(x + 16, y + 10, 2, 9, WHITE);
        gfxRect(x + 8, y + 19, 8, 2, WHITE);
    }
    else if (button->action == ACT_SETTINGS && view == VIEW_LIST)
        for (int i = 0; i < 3; i++)
            gfxRect(x + 5, y + 4 + i * 5, 12, 2, WHITE);
    if (view != VIEW_HOME || (button->action != ACT_LIBRARY && button->action != ACT_STORE))
        return;
    char text[24] = "";
    if (button->action == ACT_LIBRARY)
    {
        gfxRect(x + 36, y + 16, 10, 42, WHITE);
        gfxRect(x + 50, y + 22, 10, 36, WHITE);
        gfxRect(x + 66, y + 18, 10, 40, WHITE);
        gfxRect(x + 30, y + 60, 52, 4, WHITE);
        snprintf(text, sizeof(text), "%d %s", libraryCount, tr(STR_GAMES));
    }
    else
    {
        gfxRound(x + 46, y + 14, 20, 20, WHITE);
        gfxRound(x + 50, y + 18, 12, 14, button->color);
        gfxRound(x + 34, y + 26, 44, 38, WHITE);
        if (homeUpdates)
        {
            char count[16];
            snprintf(count, sizeof(count), "%d", homeUpdates > 9 ? 9 : homeUpdates);
            if (homeUpdates > 9)
                strcat(count, "+");
            gfxRound(x + 88, y + 5, 19, 14, AMBER);
            gfxText(x + 98 - gfxTextWidth(count) / 2, y + 7, count, WHITE, 18);
        }
    }
    const char *label = tr(button->action == ACT_LIBRARY ? STR_LIBRARY : STR_HOME_STORE);
    gfxBold(x + (112 - gfxTextWidth(label)) / 2, y + 70, label, WHITE, 108);
    gfxText(x + (112 - gfxTextWidth(text)) / 2, y + 83, text, WHITE, 108);
}

static int carouselPixels;

static void scaled(int x, int y, int size, const u16 *pixels)
{
    if (pixels)
        gfxImageScaled(x, y, size, 32, 32, pixels);
    else
        picture(x, y, size, size, NULL);
}

static void shimmer(int x, int y, int size)
{
    int step = frameCount % 180;
    if (step >= 32)
        return;
    for (int row = 0; row < size; row++)
    {
        int column = step * size / 16 - row;
        if (column >= 0 && column < size - 1)
            gfxRect(x + column, y + row, 2, 1, WHITE);
    }
}

static void drawCarousel(void)
{
    carouselPixels = glide(carouselPixels, librarySelected * 72);
    for (int index = 0; index < shelfCount; index++)
    {
        int shift = index * 72 - carouselPixels;
        if (abs(shift) > 160)
            continue;
        int near = abs(shift) < 72 ? 72 - abs(shift) : 0;
        int size = 36 + near * 22 / 72;
        int left = 128 + shift - size / 2, top = 56 - size / 2 - near / 12;
        const Game *game = gameForFile(entryAt(index)->file);
        if (index == librarySelected)
            gfxRound(left - 8, top - 8, size + 16, size + 16, pulse());
        gfxCard(left - 6, top - 6, size + 12, size + 12, CARD);
        int bob = index == librarySelected ? sinLerp(frameCount * 384 & 32767) >> 11 : 0;
        scaled(left, top + bob, size, artIcon(game ? game->id : NULL, entryAt(index)->file));
        if (index == librarySelected)
            shimmer(left, top + bob, size);
        gfxRect(left - 3, top - 4, size + 6, 2, theme->selected);
    }
    gfxBold(4, 48, "<", theme->accent, 12);
    gfxBold(246, 48, ">", theme->accent, 12);
    if (librarySelected >= shelfCount)
        return;
    const LibraryEntry *item = &entryAt(librarySelected)[0];
    const Game *game = gameForFile(item->file);
    int width = gfxTextWidth(item->title) > 236 ? 236 : gfxTextWidth(item->title);
    gfxBold(128 - width / 2, 104, item->title, INK, 236);
    if (game)
    {
        char meta[32];
        snprintf(meta, sizeof(meta), "v%s", game->state == GAME_NOT_INSTALLED ? game->version : game->localVersion);
        gfxText(128 - gfxTextWidth(meta) / 2, 119, meta, GRAY, 120);
        if (game->state == GAME_UPDATE)
            gfxRound(160, 120, 8, 8, AMBER);
    }
    if (item->lastPlayed)
        gfxText(128 - gfxTextWidth(tr(STR_LAST_PLAYED)) / 2, 133, tr(STR_LAST_PLAYED), theme->accent, 200);
    int thumb = 200 / shelfCount < 8 ? 8 : 200 / shelfCount;
    gfxRect(28, 152, 200, 3, theme->border);
    gfxRect(28 + (shelfCount > 1 ? (200 - thumb) * librarySelected / (shelfCount - 1) : 0), 152, thumb, 3, theme->accent);
}

static void changeView(View next);

static void openSheet(void)
{
    const Game *game = NULL;
    sheetFile[0] = '\0';
    sheetScroll = 0;
    if (view == VIEW_LIBRARY && librarySelected < shelfCount)
    {
        snprintf(sheetFile, sizeof(sheetFile), "%s", entryAt(librarySelected)->file);
        game = gameForFile(sheetFile);
    }
    else if (view == VIEW_LIST && current())
    {
        game = current();
        if (game->state != GAME_NOT_INSTALLED)
            snprintf(sheetFile, sizeof(sheetFile), "%s", game->file);
    }
    else
        return;
    sheetGame = game ? (int)(game - games) : -1;
    if (game)
        collectionMarkSeen(game->id);
    sheetReturn = view;
    changeView(VIEW_SHEET);
}

static void removeGame(bool saves)
{
    Game target = { 0 };
    if (sheetGame >= 0)
        target = games[sheetGame];
    snprintf(target.file, sizeof(target.file), "%s", sheetFile);
    bool ok = storageDeleteGame(&target);
    if (ok && saves)
    {
        char path[192];
        int stem = (int)strlen(sheetFile) - 4;
        snprintf(path, sizeof(path), ROMS_DIR "/saves/%.*s.sav", stem, sheetFile);
        remove(path);
        snprintf(path, sizeof(path), ROMS_DIR "/%.*s.sav", stem, sheetFile);
        remove(path);
    }
    storageLoadCatalog();
    rescan();
    filter();
    librarySelected = libraryScroll = 0;
    changeView(sheetReturn);
    if (ok)
    {
        puffStart();
        sfxPlay(SFX_BACK, settings.sound);
    }
    notify(ok ? STR_DELETED : STR_WRITE_ERROR);
}

static void drawSources(void)
{
    for (int i = sourceScroll; i < sourceScroll + SOURCE_ROWS && i < sourcesCount(); i++)
    {
        int y = 4 + (i - sourceScroll) * SOURCE_ROW_HEIGHT;
        const Source *source = sourcesGet(i);
        if (i == sourceSelected)
            gfxRound(2, y - 2, 252, 26, pulse());
        gfxCard(4, y, 246, 21, i == sourceSelected ? theme->selected : CARD);
        gfxBold(10, y + 5, source->name, INK, 88);
        gfxText(102, y + 5, source->url + 8, GRAY, 130);
        if (i == sourcesActive())
            gfxRound(236, y + 6, 8, 8, GREEN);
    }
    gfxText(6, 107, tr(STR_TRUST), GRAY, 244);
}

static void drawQueue(void)
{
    gfxBold(12, 6, tr(STR_QUEUE), INK, 232);
    for (int i = queueScroll; i < queueCount() && i < queueScroll + PICK_ROWS; i++)
    {
        const Game *game = gameById(queueId(i));
        char line[96];
        snprintf(line, sizeof(line), "%d. %s", i + 1, game ? game->name : queueId(i));
        gfxText(12, 24 + (i - queueScroll) * 18, line, INK, 232);
    }
}

static void drawSummary(void)
{
    char line[96];
    gfxBold(12, 6, tr(STR_SUMMARY), INK, 232);
    snprintf(line, sizeof(line), "%s %d   %s %d   %s %d", tr(STR_COMPLETED), queueTally(QUEUE_DONE), tr(STR_FAILED),
        queueTally(QUEUE_FAILED), tr(STR_SKIPPED), queueTally(QUEUE_SKIPPED));
    gfxText(12, 24, line, BLUE, 240);
    for (int i = 0, row = 0; i < queueTally(QUEUE_DONE) + queueTally(QUEUE_FAILED) + queueTally(QUEUE_SKIPPED) && row < 5; i++)
    {
        if (queueResult(i) != QUEUE_FAILED)
            continue;
        const Game *game = gameById(queueId(i));
        gfxText(12, 42 + row * 18, game ? game->name : queueId(i), INK, 104);
        gfxText(120, 42 + row * 18, tr(errorText(queueError(i))), CORAL, 132);
        row++;
    }
}

static void drawSystem(void)
{
    char line[96], space[24];
    int y = 20;
    gfxBold(12, 4, tr(STR_DIAGNOSTICS), INK, 232);
    snprintf(line, sizeof(line), "IP: %s", systemInfo.online ? systemInfo.address : tr(STR_OFFLINE));
    gfxText(12, y, line, INK, 232);
    const StringId labels[3] = { STR_FREE, STR_USE_ROMS, STR_USE_CACHE };
    const uint64_t sizes[3] = { systemInfo.freeBytes, systemInfo.usage.games + systemInfo.usage.saves, systemInfo.usage.cache };
    for (int i = 0; i < 3; i++)
    {
        formatSize(space, sizeof(space), sizes[i]);
        snprintf(line, sizeof(line), "%s: %s", tr(labels[i]), space);
        gfxText(12, y += 13, line, INK, 232);
    }
    snprintf(line, sizeof(line), "%s: %d/15 %s", tr(STR_BATTERY), systemInfo.batteryLevel, systemInfo.charging ? tr(STR_CHARGING) : "");
    gfxText(12, y += 13, line, INK, 232);
    snprintf(line, sizeof(line), "%s: %s (%s)", tr(STR_SOURCE), sourcesGet(sourcesActive())->name, tr(sourcesActive() ? STR_CUSTOM : STR_OFFICIAL));
    gfxText(12, y += 13, line, INK, 232);
    snprintf(line, sizeof(line), "Build %d / web %d", APP_BUILD, update.build);
    gfxText(12, y += 13, line, INK, 232);
    gfxText(12, y += 13, tr(systemInfo.hasBackup ? STR_HAS_BACKUP : STR_NO_BACKUP), GRAY, 232);
}

static void drawProfile(void)
{
    char line[96], played[24];
    int installed = 0;
    for (int i = 0; i < gameCount; i++)
        installed += games[i].state != GAME_NOT_INSTALLED;
    clockText(played, sizeof(played), profileSeconds());
    gfxBold(12, 3, profileName(), INK, 232);
    snprintf(line, sizeof(line), "%s %lu  -  %s %s", tr(STR_LAUNCHES), (unsigned long)profileLaunches(), tr(STR_PLAY_TIME), played);
    gfxText(12, 17, line, GRAY, 240);
    snprintf(line, sizeof(line), "%s %d  -  * %d", tr(STR_INSTALLED), installed, profileStarRecord());
    gfxText(12, 29, line, GRAY, 240);
    for (int i = 0; i < ACH_COUNT; i++)
    {
        bool has = profileHas(i);
        gfxRound(12, 46 + i * 15, 9, 9, has ? GREEN : SHADOW);
        gfxText(28, 45 + i * 15, tr(STR_ACH_DOWNLOAD + i), has ? INK : GRAY, 224);
    }
}

static void drawOffers(void)
{
    for (int i = offerScroll; i < offerCount && i < offerScroll + PICK_ROWS; i++)
    {
        int y = 20 + (i - offerScroll) * PICK_ROW_HEIGHT;
        gfxCard(4, y, 246, 18, i == offerSelected ? theme->selected : CARD);
        gfxText(10, y + 4, offers[i].name, INK, 176);
        char size[24];
        formatSize(size, sizeof(size), offers[i].size);
        gfxText(190, y + 4, size, GRAY, 56);
    }
    gfxBold(12, 4, tr(STR_CHOOSE_FILE), INK, 232);
    if (!offerCount)
        gfxText(20, 80, tr(STR_EMPTY), GRAY, 230);
}

static void drawBottom(void)
{
    Button list[MAX_BUTTONS];
    int count = buttons(list);
    Game *game = current();
    gfxTarget(SCREEN_BOTTOM);
    gfxOffset(0);
    gfxBackground(frameCount);
    gfxOffset(slide());
    for (int i = 0; i < count; i++)
    {
        Button *button = &list[i];
        if (view != VIEW_LIST && view != VIEW_LIBRARY && i == focus)
            gfxRound(button->x - 3, button->y - 3, button->width + 6, button->height + 6, pulse());
        touchPosition held = { 0 };
        bool touching = keysHeld() & KEY_TOUCH;
        if (touching)
            touchRead(&held);
        gfxButton(button->x, button->y, button->width, button->height, button->color,
            touching && held.px >= button->x && held.px < button->x + button->width && held.py >= button->y && held.py < button->y + button->height);
        gfxText(button->x + (button->width - gfxTextWidth(button->label)) / 2, button->y + button->height / 2 - 5, button->label, WHITE, button->width);
    }
    for (int i = 0; i < count; i++)
        drawIcon(&list[i]);
    if (view == VIEW_LIST)
    {
        listPixels = glide(listPixels, scroll * ROW_HEIGHT);
        pillX = glide(pillX, tab == 0 ? 2 : tab == 1 ? 67 : 144);
        gfxRound(pillX + 4, 23, tab == 0 ? 54 : tab == 1 ? 66 : 48, 3, theme->accent);
        gfxClip(LIST_TOP - 2, LIST_TOP + ROWS * ROW_HEIGHT);
        for (int index = listPixels / ROW_HEIGHT; index <= listPixels / ROW_HEIGHT + ROWS && index < visibleCount; index++)
        {
            Game *item = &games[visible[index]];
            int y = LIST_TOP + index * ROW_HEIGHT - listPixels;
            if (index == selected)
                gfxRound(2, y - 2, 244, 36, pulse());
            gfxCard(4, y, 240, 32, index == selected ? theme->selected : CARD);
            picture(6, y, 32, 32, artIcon(item->id, item->file));
            bool fresh = !collectionSeen(item->id);
            gfxText(44, y + 5, item->name, INK, fresh ? 152 : 192);
            if (fresh)
            {
                gfxRound(200, y + 3, 40, 12, CORAL);
                gfxText(203, y + 4, tr(STR_NEW), WHITE, 38);
            }
            char size[24], text[48];
            formatSize(size, sizeof(size), item->size);
            snprintf(text, sizeof(text), "v%s  %s", item->version, size);
            gfxText(44, y + 18, text, GRAY, 110);
            badge(160, y + 16, item);
        }
        gfxClip(0, 192);
        if (!visibleCount)
            gfxText(20, 80, tr(STR_EMPTY), GRAY, 230);
        if (visibleCount > ROWS)
        {
            gfxRect(250, LIST_TOP, 4, ROWS * ROW_HEIGHT, SHADOW);
            gfxRect(250, LIST_TOP + scroll * ROWS * ROW_HEIGHT / visibleCount, 4, ROWS * ROWS * ROW_HEIGHT / visibleCount, CYAN);
        }
    }
    else if (view == VIEW_DETAIL && game)
    {
        gfxWrap(12, 12, game->name, INK, 232, 2);
        badge(12, 38, game);
        drawChips(96, 38, game->tags);
        gfxRect(12, 5, 232, 3, accentFromCover(game->coverHash, artCover(game->id), settings.dark, theme->accent));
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
        snprintf(builds, sizeof(builds), "Build %d / web %d", APP_BUILD, update.build);
        if (settingsPage == 2)
            gfxText(128 - gfxTextWidth(builds) / 2, 148, builds, GRAY, 200);
    }
    else if (view == VIEW_POWER)
        gfxBold(12, 10, tr(STR_POWER), INK, 232);
    else if (view == VIEW_QUEUE)
        drawQueue();
    else if (view == VIEW_SUMMARY)
        drawSummary();
    else if (view == VIEW_SYSTEM)
        drawSystem();
    else if (view == VIEW_PROFILE)
        drawProfile();
    else if (view == VIEW_SEND)
        drawOffers();
    else if (view == VIEW_PEERS)
        gfxBold(12, 8, tr(peerCount ? STR_CHOOSE_PEER : STR_NO_PEERS), INK, 232);
    else if (view == VIEW_SOURCES)
        drawSources();
    else if (view == VIEW_SOURCE_DELETE)
    {
        gfxWrap(12, 24, tr(STR_ASK_SOURCE_DELETE), CORAL, 232, 3);
        gfxBold(12, 64, sourcesGet(sourceSelected)->name, INK, 232);
    }
    else if (view == VIEW_KEYBOARD)
        keyboardDraw();
    else if (view == VIEW_LIBRARY)
    {
        libraryPixels = glide(libraryPixels, libraryScroll * 32);
        gfxClip(2, 168);
        if (settings.carousel)
            drawCarousel();
        for (int index = settings.carousel ? shelfCount : libraryPixels / 32; index <= libraryPixels / 32 + 5 && index < shelfCount; index++)
        {
            const Game *game = gameForFile(entryAt(index)->file);
            int y = 6 + index * 32 - libraryPixels;
            if (index == librarySelected)
                gfxRound(4, y - 2, 246, 31, pulse());
            gfxCard(6, y, 242, 27, index == librarySelected ? theme->selected : CARD);
            int bob = index == librarySelected ? sinLerp(frameCount * 384 & 32767) >> 11 : 0;
            picture(10, y - 2 + bob, 32, 32, artIcon(game ? game->id : NULL, entryAt(index)->file));
            if (index == librarySelected)
                shimmer(10, y - 2 + bob, 32);
            gfxBold(48, y + 4, entryAt(index)->title, INK, 186);
            if (game)
            {
                char meta[32];
                snprintf(meta, sizeof(meta), "v%s", game->state == GAME_NOT_INSTALLED ? game->version : game->localVersion);
                gfxText(48, y + 15, meta, GRAY, 120);
                if (game->state == GAME_UPDATE)
                    gfxRound(228, y + 16, 8, 8, AMBER);
            }
            if (entryAt(index)->lastPlayed)
                gfxRound(214, y + 16, 8, 8, theme->accent);
            if (collectionFavorite(entryAt(index)->file))
                drawStar(200, y + 16, AMBER);
            if (index == librarySelected)
                gfxBold(238, y + 8, ">", theme->accent, 12);
        }
        gfxClip(0, 192);
        if (!shelfCount)
            gfxText(20, 80, tr(STR_EMPTY), GRAY, 230);
    }
    else if (view == VIEW_UPDATE)
        {
        gfxWrap(12, 24, tr(STR_UPDATE_FOUND), INK, 232, 2);
        gfxWrap(12, 56, update.notes, GRAY, 232, 3);
    }
    else if (view == VIEW_BUSY)
    {
        drawProgress();
        waitDraw(transferTotal ? (int)((uint64_t)transferred * 100 / transferTotal) : receiving ? 0 : -1);
    }
    else if (view == VIEW_SHEET)
    {
        const Game *game = sheetGame >= 0 ? &games[sheetGame] : NULL;
        gfxBold(12, 8, game ? game->name : sheetFile, INK, 212);
        if (game)
            gfxRect(4, 8, 4, 140, accentFromCover(game->coverHash, artCover(game->id), settings.dark, theme->accent));
        if (game)
        {
            char meta[96], size[24];
            formatSize(size, sizeof(size), game->size);
            snprintf(meta, sizeof(meta), "%s · v%s · %s", game->author, game->version, size);
            gfxText(12, 20, meta, GRAY, 212);
            drawChips(12, 32, game->tags);
        }
        const char *text = game ? game->description : sheetFile;
        int top = 47, rows = 10, lines = 0, skip = sheetScroll;
        if (game && game->state == GAME_UPDATE)
        {
            char jump[48];
            snprintf(jump, sizeof(jump), "v%s -> v%s", game->localVersion, game->version);
            gfxBold(12, 47, jump, BLUE, 232);
            int changes = game->changelog[0] ? gfxScroll(12, 60, game->changelog, BLUE, 232, sheetScroll, 8) + 1 : 0;
            int shown = changes > sheetScroll ? changes - sheetScroll : 0;
            top = 60 + shown * 11;
            rows = 8 - shown;
            skip = sheetScroll > changes ? sheetScroll - changes : 0;
            lines = changes;
        }
        int visibleRows = game && game->state == GAME_UPDATE ? 8 : 10;
        lines += gfxScroll(12, top, text, INK, 232, skip, rows > 0 ? rows : 0);
        if (sheetScroll > (lines > visibleRows ? lines - visibleRows : 0))
            sheetScroll = lines > visibleRows ? lines - visibleRows : 0;
    }
    else if (view == VIEW_ERASE)
        gfxBold(12, 20, sheetFile, INK, 232);
    else if (view == VIEW_GIFT && current())
    {
        const u16 *icon = artIcon(current()->id, current()->file);
        gfxBold(12, 6, current()->name, INK, 232);
        giftDraw(icon);
        if (!giftStarted())
            gfxText(48, 164, tr(STR_OPEN_GIFT), INK, 200);
    }
    else if (view == VIEW_BATTERY)
        gfxWrap(12, 40, tr(STR_LOW_BATTERY), CORAL, 232, 3);
    else if (view == VIEW_UTILS)
        gfxBold(12, 14, tr(STR_UTILITIES), INK, 232);
    else if (view == VIEW_SAVES)
    {
        gfxWrap(12, 8, saves.save + 4, INK, 232, 3);
        gfxText(12, 46, tr(saves.hasSave ? STR_HAS_SAVE : STR_NO_SAVE), GRAY, 232);
        gfxText(12, 60, tr(saves.hasBackup ? STR_HAS_BACKUP : STR_NO_BACKUP), GRAY, 232);
    }
    else if (view == VIEW_SAVES_CONFIRM)
        gfxWrap(12, 30, tr(saveChoice == ACT_SAVE_RESTORE ? STR_ASK_RESTORE : STR_ASK_DROP), CORAL, 232, 4);
    else if (view == VIEW_ROLLBACK)
        gfxWrap(12, 30, tr(STR_ASK_ROLLBACK), CORAL, 232, 4);
    else if (view == VIEW_REPAIR)
        gfxWrap(12, 30, tr(STR_DAMAGED), CORAL, 232, 4);
    else if (view == VIEW_STORAGE)
    {
        const StringId labels[3] = { STR_USE_GAMES, STR_USE_SAVES, STR_USE_CACHE };
        const uint64_t sizes[3] = { usage.games, usage.saves, usage.cache };
        gfxBold(12, 14, tr(STR_STORAGE), INK, 232);
        for (int i = 0; i < 3; i++)
        {
            char size[24];
            formatSize(size, sizeof(size), sizes[i]);
            gfxText(12, 40 + i * 22, tr(labels[i]), INK, 150);
            gfxText(180, 40 + i * 22, size, BLUE, 70);
        }
    }
    else if (view == VIEW_RECEIVED)
    {
        gfxBold(12, 14, tr(STR_RECEIVED), INK, 232);
        gfxWrap(12, 36, received.path, GRAY, 232, 4);
    }
    else if (view == VIEW_ERROR)
        gfxWrap(12, 24, tr(errorText(lastError)), CORAL, 232, 6);
    if (messageFrames > 0 || !isDSiMode())
    {
        gfxOffset(0);
        char note[64];
        if (messageFrames > 0 && message == STR_UPDATED)
            snprintf(note, sizeof(note), "%s %d!", tr(message), APP_BUILD);
        else
            snprintf(note, sizeof(note), "%s", tr(messageFrames > 0 ? message : STR_NOT_DSI));
        int width = gfxTextWidth(note) + 16 > 252 ? 252 : gfxTextWidth(note) + 16;
        int edge = messageFrames < 8 ? messageFrames : messageFrames > 82 ? 90 - messageFrames : 8;
        int top = messageFrames > 0 ? 192 - edge * 5 / 2 : 172;
        gfxCard(128 - width / 2, top, width, 17, CARD);
        gfxText(136 - width / 2, top + 4, note, INK, width - 12);
    }
}

static void render(void)
{
    static unsigned pass;
    bool top = animation > 0 || (++pass & 1);
    int screens = top ? 3 : 2;
    artFrame();
    setBrightness(3, (view == VIEW_GIFT ? giftGlow() : 0) - animation / 2);
    sfxUpdate();
    if (top)
    {
        drawTop();
        confettiDraw();
    }
    drawBottom();
    confettiDraw();
    puffDraw();
    gfxPresent(screens);
    renderedFrames++;
    if (frameCount - fpsStart >= 60)
    {
        shownFps = renderedFrames * 60 / (int)(frameCount - fpsStart);
        renderedFrames = 0;
        fpsStart = frameCount;
    }
    if (animation > 0)
        animation--;
}

static void changeView(View next)
{
    if (next != view && next != VIEW_BUSY)
        sfxPlay(SFX_TRANSITION, settings.sound);
    static const u8 depth[] = { [VIEW_HOME] = 0, [VIEW_LIST] = 1, [VIEW_LIBRARY] = 1, [VIEW_DETAIL] = 2, [VIEW_SHEET] = 2, [VIEW_SETTINGS] = 2,
        [VIEW_UPDATE] = 2, [VIEW_GIFT] = 3, [VIEW_CONFIRM] = 3, [VIEW_UTILS] = 3, [VIEW_SOURCES] = 3, [VIEW_SAVES] = 3, [VIEW_ERASE] = 3,
        [VIEW_REPAIR] = 3, [VIEW_BATTERY] = 4, [VIEW_BUSY] = 4, [VIEW_ERROR] = 4, [VIEW_SAVES_CONFIRM] = 4, [VIEW_ROLLBACK] = 4,
        [VIEW_STORAGE] = 4, [VIEW_RECEIVED] = 4, [VIEW_SOURCE_DELETE] = 4, [VIEW_KEYBOARD] = 4,
        [VIEW_QUEUE] = 2, [VIEW_SUMMARY] = 4, [VIEW_SYSTEM] = 3, [VIEW_PROFILE] = 3, [VIEW_SEND] = 3, [VIEW_PEERS] = 4, [VIEW_POWER] = 4 };
    direction = depth[next] < depth[view] ? -1 : 1;
    if (next == VIEW_DETAIL && view == VIEW_LIST && current())
    {
        shotIndex = 0;
        collectionMarkSeen(current()->id);
    }
    if (next == VIEW_BUSY)
        waitReset();
    if (next == VIEW_HOME)
        refreshHome();
    animation = next == VIEW_BUSY ? 0 : 12;
    view = next;
    focus = 0;
}

static bool tick(void)
{
    if (frameCount - drawnFrame >= (transferTotal ? 2 : 1))
    {
        drawnFrame = frameCount;
        scanKeys();
        u32 keys = keysDown();
        if (keys & KEY_B)
            cancelRequested = true;
        if (queueRunning && (keys & KEY_SELECT))
            cancelRequested = queueAborted = true;
        else if (keys & KEY_SELECT)
        {
            if (powerArmed && frameCount - powerArmed < 180)
                cancelRequested = powerPending = true;
            else
            {
                powerArmed = frameCount;
                notify(STR_POWER_AGAIN);
            }
        }
        if (keys & KEY_TOUCH)
        {
            touchPosition point;
            touchRead(&point);
            if (point.px >= 28 && point.px < 228 && point.py >= 144 && point.py < 176)
            {
                cancelRequested = true;
                if (queueRunning && point.px >= 128)
                    queueAborted = true;
            }
        }
        waitInput();
        render();
    }
    return !cancelRequested;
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
    receiving = false;
    busyTitle = download ? STR_DOWNLOADING : STR_SYNCING;
    cancelRequested = false;
    startFrame = frameCount;
    transferred = 0;
    transferTotal = download ? game->size : 0;
    snprintf(transferName, sizeof(transferName), "%s", download ? game->name : "");
    changeView(VIEW_BUSY);
    render();
    lastError = download ? syncDownload(game, tick) : syncStore(tick);
    storageLoadCatalog();
    freeBytes = storageFreeBytes();
    filter();
    sfxPlay(lastError == NET_OK ? SFX_DONE : SFX_ERROR, settings.sound);
    artReset();
    giftReset();
    giftCursor = QUEUE_CAPACITY;
    if (download && lastError == NET_OK)
        profileUnlock(ACH_DOWNLOAD);
    if (download && lastError == NET_OK)
        rescan();
    checkCollection();
    changeView(download && lastError == NET_OK ? VIEW_GIFT : VIEW_LIST);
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
    downloading = cancelRequested = receiving = false;
    busyTitle = STR_SYNCING;
    transferTotal = 0;
    changeView(VIEW_BUSY);
    NetError error = updateCheck(&update, tick);
    changeView(VIEW_LIST);
    if (error == NET_OK)
    {
        updateChecked = true;
        updateAvailable = update.build > APP_BUILD && APP_BUILD > 0;
    }
    if (error == NET_OK && update.build > APP_BUILD && APP_BUILD > 0)
    {
        changeView(VIEW_UPDATE);
        sfxPlay(SFX_DONE, settings.sound);
    }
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
    receiving = false;
    busyTitle = STR_DOWNLOADING;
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
    profileFlush();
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
    sfxInit();
    sfxMusic(settings.music);
}

static void launchTransition(void)
{
    sfxMusic(0);
    sfxPlay(SFX_CONFIRM, settings.sound);
    setBrightness(3, 0);
    irisClose();
    for (int i = 0; i < 8; i++)
        swiWaitForVBlank();
}

static void play(const char *file)
{
    char path[160];
    snprintf(path, sizeof(path), ROMS_DIR "/%s", file);
    collectionTouchRecent(file);
    profileBeginSession(file);
    launchTransition();
    libraryLaunch(path);
    profileCancelSession();
    restoreServices();
    notify(STR_LAUNCH_FAILED);
}

static void launchTwilight(void)
{
    launchTransition();
    libraryLaunch(TWILIGHT_PATH);
    restoreServices();
    notify(STR_LAUNCH_FAILED);
}

static bool quietTick(void)
{
    if (frameCount != drawnFrame)
    {
        drawnFrame = frameCount;
        render();
    }
    scanKeys();
    if (!keysDown())
        return true;
    swallowInput = true;
    return false;
}

static void checkUpdateQuietly(void)
{
    checkingUpdate = true;
    NetError error = updateCheck(&update, quietTick);
    checkingUpdate = false;
    if (error != NET_OK)
        return;
    updateChecked = true;
    updateAvailable = update.build > APP_BUILD && APP_BUILD > 0;
    if (updateAvailable)
        notify(STR_UPDATE_HINT);
}

static void openStore(void)
{
    changeView(VIEW_LIST);
    reload();
    scanKeys();
    if (sdReady && !(keysHeld() & KEY_B))
        transfer(false);
    if (view == VIEW_LIST && netOnline() && !updateChecked)
        checkUpdateQuietly();
}

static void selectTool(void)
{
    if (view == VIEW_SHEET)
    {
        toolGame = sheetGame;
        snprintf(toolFile, sizeof(toolFile), "%s", sheetFile);
    }
    else if (current())
    {
        toolGame = (int)(current() - games);
        snprintf(toolFile, sizeof(toolFile), "%s", current()->file);
    }
    toolReturn = view;
}

static void verify(void)
{
    const Game *game = &games[toolGame];
    if (!game->sha256[0])
    {
        notify(STR_NO_HASH);
        return;
    }
    downloading = cancelRequested = receiving = false;
    busyTitle = STR_VERIFYING;
    startFrame = frameCount;
    transferred = 0;
    transferTotal = game->size;
    snprintf(transferName, sizeof(transferName), "%s", game->name);
    changeView(VIEW_BUSY);
    NetError error = verifyRom(game->file, game->size, game->sha256, tick);
    sfxPlay(error == NET_OK ? SFX_DONE : SFX_ERROR, settings.sound);
    changeView(error == NET_OK || error == NET_CANCELLED ? toolReturn : VIEW_REPAIR);
    if (error == NET_OK)
        notify(STR_VERIFIED);
    else if (error == NET_CANCELLED)
        notify(STR_CANCELLED);
}

static void openUtilities(void)
{
    canRollback = sdReady && rollbackAvailable();
    changeView(VIEW_UTILS);
}

static void receive(void)
{
    if (!sdReady)
    {
        notify(STR_NO_SD);
        return;
    }
    downloading = cancelRequested = false;
    receiving = true;
    busyTitle = STR_LAN;
    transferred = transferTotal = 0;
    lanText[0] = '\0';
    received.name[0] = '\0';
    changeView(VIEW_BUSY);
    netClose();
    NetError error = netStart(tick);
    if (error == NET_OK)
    {
        char address[16];
        lanAddress(address, sizeof(address));
        snprintf(lanText, sizeof(lanText), "%s:%d", address, LAN_PORT);
        error = lanReceive(&received, &transferTotal, tick);
    }
    storageLoadCatalog();
    rescan();
    filter();
    librarySelected = libraryScroll = 0;
    freeBytes = storageFreeBytes();
    artReset();
    sfxPlay(error == NET_OK ? SFX_DONE : SFX_ERROR, settings.sound);
    if (error == NET_OK)
        changeView(VIEW_RECEIVED);
    else
    {
        openUtilities();
        notify(errorText(error));
    }
}

static void showSources(void)
{
    if (sourceSelected >= sourcesCount())
        sourceSelected = sourcesCount() - 1;
    sourceScroll = sourceSelected < SOURCE_ROWS ? 0 : sourceSelected - SOURCE_ROWS + 1;
    changeView(VIEW_SOURCES);
}

static bool probeSource(const char *url)
{
    downloading = cancelRequested = receiving = false;
    busyTitle = STR_CHECKING;
    transferTotal = 0;
    changeView(VIEW_BUSY);
    render();
    NetError error = syncProbe(url, tick);
    if (error == NET_OK)
        return true;
    sfxPlay(SFX_ERROR, settings.sound);
    notify(errorText(error));
    return false;
}

static void switchSource(int index)
{
    queueClear();
    if (!sourcesSetActive(index))
        notify(STR_WRITE_ERROR);
    storageLoadCatalog();
    artReset();
    selected = scroll = tab = 0;
    filter();
    transfer(false);
}

static void useSource(int index)
{
    if (index && index != sourcesActive() && !probeSource(sourcesGet(index)->url))
    {
        showSources();
        return;
    }
    switchSource(index);
}

static void editSource(int index, const char *name, const char *url)
{
    if (index < 0 && sourcesCount() == MAX_SOURCES)
    {
        notify(STR_SOURCES_FULL);
        return;
    }
    editIndex = index;
    purpose = INPUT_SOURCE;
    editingUrl = false;
    snprintf(editName, sizeof(editName), "%s", name);
    snprintf(editUrl, sizeof(editUrl), "%s", url);
    keyboardOpen(tr(STR_NAME_TITLE), editName, KEYBOARD_TEXT, SOURCE_NAME_SIZE - 1);
    changeView(VIEW_KEYBOARD);
}

static void openUrlKeyboard(void)
{
    editingUrl = true;
    keyboardOpen(tr(STR_URL_TITLE), editUrl, KEYBOARD_URL, SOURCE_URL_SIZE - 2);
    changeView(VIEW_KEYBOARD);
}

static void acceptKeyboard(void)
{
    if (!editingUrl)
    {
        if (!sourcesValidName(keyboardText()))
        {
            notify(STR_BAD_NAME);
            return;
        }
        snprintf(editName, sizeof(editName), "%s", keyboardText());
        openUrlKeyboard();
        return;
    }
    char url[SOURCE_URL_SIZE];
    snprintf(editUrl, sizeof(editUrl), "%s", keyboardText());
    if (!sourcesNormalize(editUrl, url, sizeof(url)))
    {
        notify(STR_BAD_URL);
        return;
    }
    if (!probeSource(url))
    {
        openUrlKeyboard();
        return;
    }
    int slot = sourcesSave(editIndex, editName, url);
    if (slot < 0)
    {
        notify(STR_WRITE_ERROR);
        showSources();
        return;
    }
    sourceSelected = slot;
    if (editIndex < 0)
        profileUnlock(ACH_SOURCE);
    switchSource(slot);
}

static void showShot(int step)
{
    const Game *game = current();
    if (!game || !game->shotCount)
        return;
    int next = (shotIndex + step + game->shotCount + 1) % (game->shotCount + 1);
    if (next)
    {
        char key[64];
        snprintf(key, sizeof(key), "%s-%s", game->id, game->shotHash[next - 1]);
        if (!storageLoadImage("shots", key, shotPixels, 128 * 96))
        {
            downloading = cancelRequested = receiving = false;
            busyTitle = STR_SYNCING;
            transferTotal = 0;
            changeView(VIEW_BUSY);
            render();
            NetError error = syncShot(game, next - 1, tick);
            changeView(VIEW_DETAIL);
            if (error != NET_OK || !storageLoadImage("shots", key, shotPixels, 128 * 96))
            {
                shotIndex = 0;
                notify(error != NET_OK ? errorText(error) : STR_WRITE_ERROR);
                return;
            }
        }
    }
    shotIndex = next;
}

static void cycleTag(void)
{
    static char tags[MAX_TAGS][TAG_SIZE];
    int count = filtersTags(tags), next = 0;
    while (next < count && strcmp(tags[next], tagFilter))
        next++;
    next = tagFilter[0] ? next + 1 : 0;
    strcpy(tagFilter, next < count ? tags[next] : "");
}

static void refreshStore(void)
{
    selected = scroll = 0;
    filter();
}

static void finishSearch(bool accepted)
{
    if (accepted)
        snprintf(searchQuery, sizeof(searchQuery), "%s", keyboardText());
    changeView(VIEW_LIST);
    refreshStore();
}

static void selectGame(const char *id)
{
    searchQuery[0] = tagFilter[0] = '\0';
    tab = selected = scroll = 0;
    filter();
    for (int i = 0; i < visibleCount; i++)
        if (!strcmp(games[visible[i]].id, id))
            selected = i;
    scroll = selected < ROWS ? 0 : selected - ROWS + 1;
}

static void showGift(int index)
{
    giftCursor = index;
    selectGame(queueId(index));
    giftReset();
    artReset();
    swallowInput = true;
    changeView(VIEW_GIFT);
}

static void runQueue(void)
{
    if (!sdReady || !queueCount())
    {
        notify(STR_NO_SD);
        return;
    }
    downloading = cancelRequested = receiving = queueAborted = false;
    busyTitle = STR_DOWNLOADING;
    transferred = transferTotal = 0;
    queueRunning = true;
    changeView(VIEW_BUSY);
    for (queuePosition = 0; queuePosition < queueCount(); queuePosition++)
    {
        const Game *game = gameById(queueId(queuePosition));
        if (queueAborted || !game || game->state == GAME_INSTALLED)
        {
            queueSetResult(queuePosition, QUEUE_SKIPPED, NET_OK);
            continue;
        }
        cancelRequested = false;
        startFrame = frameCount;
        transferred = 0;
        transferTotal = game->size;
        snprintf(transferName, sizeof(transferName), "%s", game->name);
        render();
        NetError error = syncDownload(game, tick);
        queueSetResult(queuePosition, error == NET_OK ? QUEUE_DONE : error == NET_CANCELLED ? QUEUE_SKIPPED : QUEUE_FAILED, error);
        if (error == NET_NO_WIFI || error == NET_CERT || error == NET_CLOCK)
            queueAborted = true;
    }
    queueRunning = false;
    queueFinish();
    storageLoadCatalog();
    freeBytes = storageFreeBytes();
    rescan();
    filter();
    artReset();
    if (queueTally(QUEUE_DONE))
        profileUnlock(ACH_DOWNLOAD);
    sfxPlay(queueTally(QUEUE_FAILED) ? SFX_ERROR : SFX_DONE, settings.sound);
    swallowInput = true;
    changeView(VIEW_SUMMARY);
}

static void openSystem(void)
{
    systemMeasure(&systemInfo);
    changeView(VIEW_SYSTEM);
}

static void prepareTransfer(StringId title, uint32_t total, const char *name)
{
    downloading = cancelRequested = receiving = false;
    busyTitle = title;
    startFrame = frameCount;
    transferred = 0;
    transferTotal = total;
    snprintf(transferName, sizeof(transferName), "%s", name);
    changeView(VIEW_BUSY);
    render();
}

static void searchPeers(void)
{
    netClose();
    prepareTransfer(STR_SEARCHING, 0, "");
    NetError error = netStart(tick);
    if (error == NET_OK)
        error = d2dDiscover(peers, &peerCount, tick);
    changeView(VIEW_PEERS);
    if (error != NET_OK)
        notify(errorText(error));
}

static void sendOffer(const char *address)
{
    const Offer *offer = &offers[offerSelected];
    char target[16];
    snprintf(target, sizeof(target), "%s", address);
    netClose();
    prepareTransfer(STR_HASHING, offer->size, offer->name);
    NetError error = netStart(tick);
    if (error == NET_OK)
        error = d2dHash(offer, offerHash, tick);
    if (error == NET_OK)
    {
        busyTitle = STR_SENDING;
        startFrame = frameCount;
        transferred = 0;
        error = d2dSend(offer, offerHash, target, tick);
    }
    sfxPlay(error == NET_OK ? SFX_DONE : SFX_ERROR, settings.sound);
    swallowInput = true;
    changeView(VIEW_SEND);
    notify(error == NET_OK ? STR_SENT : errorText(error));
}

static void openKeyboard(InputPurpose next, StringId title, const char *initial, KeyboardMode mode, int limit)
{
    purpose = next;
    keyboardOpen(tr(title), initial, mode, limit);
    changeView(VIEW_KEYBOARD);
}

static void finishInput(bool accepted)
{
    if (purpose == INPUT_SEARCH)
        finishSearch(accepted);
    else if (purpose == INPUT_NAME)
    {
        if (accepted && !profileRename(keyboardText()))
            notify(STR_WRITE_ERROR);
        changeView(VIEW_PROFILE);
    }
    else if (purpose == INPUT_BIRTHDAY)
    {
        bool saved = !accepted || profileSetBirthday(keyboardText());
        applyTheme();
        changeView(VIEW_PROFILE);
        if (!saved)
            notify(STR_BAD_DATE);
    }
    else if (purpose == INPUT_PEER)
    {
        unsigned part[4];
        char extra;
        bool valid = sscanf(keyboardText(), "%u.%u.%u.%u%c", &part[0], &part[1], &part[2], &part[3], &extra) == 4
            && part[0] < 256 && part[1] < 256 && part[2] < 256 && part[3] < 256;
        if (accepted && valid)
            sendOffer(keyboardText());
        else
        {
            changeView(VIEW_PEERS);
            if (accepted)
                notify(STR_BAD_IP);
        }
    }
    else if (accepted)
        acceptKeyboard();
    else
        showSources();
}

static void openPower(void)
{
    if (view != VIEW_POWER)
        powerReturn = view;
    changeView(VIEW_POWER);
}

static void leaveServices(void)
{
    profileFlush();
    storageSaveSettings();
    sfxShutdown();
    netShutdown();
}

static void toggleMute(void)
{
    settings.mute = !settings.mute;
    sfxMute(settings.mute);
    sfxMusic(settings.music);
    if (!sdReady || !storageSaveSettings())
        notify(STR_WRITE_ERROR);
}

static void restartShop(void)
{
    const char *target = selfPath && !strncmp(selfPath, "sd:/", 4) ? selfPath : BOOT_PATH;
    profileFlush();
    launchTransition();
    libraryLaunch(target);
    restoreServices();
    notify(STR_LAUNCH_FAILED);
}

static void showSettingsPage(int page)
{
    direction = page > settingsPage ? 1 : -1;
    settingsPage = page;
    animation = 12;
    focus = page;
}

static void run(Action action)
{
    sfxPlay(action == ACT_BACK ? SFX_BACK : SFX_CONFIRM, settings.sound);
    bool writes = action == ACT_PRIMARY || action == ACT_INSTALL || (action == ACT_RETRY && downloading) || action == ACT_ROLLBACK_CONFIRM || action == ACT_RECEIVE
        || action == ACT_QUEUE_START || action == ACT_UPDATE_ALL;
    if (writes && !batteryAccepted && batteryLow())
    {
        pendingAction = action;
        batteryReturn = view;
        changeView(VIEW_BATTERY);
        return;
    }
    switch (action)
    {
        case ACT_TAB_ALL:
        case ACT_TAB_INSTALLED:
        case ACT_TAB_UPDATES:
            setTab(action - ACT_TAB_ALL);
            break;
        case ACT_PAGE_GENERAL:
            showSettingsPage(0);
            break;
        case ACT_PAGE_SCREEN:
            showSettingsPage(1);
            break;
        case ACT_PAGE_SYSTEM:
            showSettingsPage(2);
            break;
        case ACT_POWER:
            openPower();
            break;
        case ACT_SHUTDOWN:
            leaveServices();
            systemShutDown();
            for (int i = 0; i < 180; i++)
                swiWaitForVBlank();
            restoreServices();
            break;
        case ACT_RESTART:
            restartShop();
            break;
        case ACT_MUTE:
            toggleMute();
            break;
        case ACT_SAVER_DELAY:
        case ACT_SAVER_STYLE:
            if (action == ACT_SAVER_DELAY)
                settings.saverDelay = (settings.saverDelay + 1) % 4;
            else
                settings.saverStyle = (settings.saverStyle + 1) % SAVER_STYLES;
            if (!sdReady || !storageSaveSettings())
                notify(STR_WRITE_ERROR);
            break;
        case ACT_BIRTHDAY:
            openKeyboard(INPUT_BIRTHDAY, STR_BIRTHDAY_TITLE, profileBirthday(), KEYBOARD_URL, 5);
            break;
        case ACT_SOURCES:
            sourceSelected = sourcesActive();
            showSources();
            break;
        case ACT_SOURCE_USE:
            useSource(sourceSelected);
            break;
        case ACT_SOURCE_OFFICIAL:
            sourceSelected = 0;
            useSource(0);
            break;
        case ACT_SOURCE_EDIT:
            editSource(sourceSelected, sourcesGet(sourceSelected)->name, sourcesGet(sourceSelected)->url);
            break;
        case ACT_SOURCE_ADD:
            editSource(-1, "", "https://");
            break;
        case ACT_SOURCE_COPY:
            editSource(-1, "Mirror", sourcesGet(0)->url);
            break;
        case ACT_SOURCE_DELETE:
            changeView(VIEW_SOURCE_DELETE);
            break;
        case ACT_SOURCE_ERASE:
        {
            bool wasActive = sourceSelected == sourcesActive();
            bool ok = sourcesRemove(sourceSelected);
            if (wasActive)
            {
                storageLoadCatalog();
                artReset();
                selected = scroll = tab = 0;
                filter();
            }
            showSources();
            notify(ok ? STR_DELETED : STR_WRITE_ERROR);
            break;
        }
        case ACT_SEARCH:
            openKeyboard(INPUT_SEARCH, STR_SEARCH_TITLE, searchQuery, KEYBOARD_TEXT, sizeof(searchQuery) - 1);
            break;
        case ACT_TAG:
            cycleTag();
            refreshStore();
            break;
        case ACT_SORT:
            settings.storeSort = (settings.storeSort + 1) % STORE_SORT_COUNT;
            storageSaveSettings();
            refreshStore();
            break;
        case ACT_CLEAR_SEARCH:
            searchQuery[0] = tagFilter[0] = '\0';
            refreshStore();
            break;
        case ACT_SHOT_PREVIOUS:
            showShot(-1);
            break;
        case ACT_SHOT_NEXT:
            showShot(1);
            break;
        case ACT_FAVORITE:
            if (!collectionToggleFavorite(sheetFile))
                notify(STR_WRITE_ERROR);
            arrange();
            for (int i = 0; i < shelfCount; i++)
                if (!strcmp(entryAt(i)->file, sheetFile))
                    librarySelected = i;
            libraryScroll = librarySelected < 5 ? 0 : librarySelected - 4;
            break;
        case ACT_SHELF_FILTER:
        case ACT_SHELF_SORT:
            if (action == ACT_SHELF_FILTER)
                settings.shelfFilter = (settings.shelfFilter + 1) % SHELF_COUNT;
            else
                settings.shelfSort = (settings.shelfSort + 1) % SHELF_SORT_COUNT;
            storageSaveSettings();
            librarySelected = libraryScroll = libraryPixels = carouselPixels = 0;
            arrange();
            break;
        case ACT_SHELF_DETAILS:
            openSheet();
            break;
        case ACT_ENQUEUE:
            if (current())
                notify(queueAdd(current()->id) ? STR_QUEUED : STR_ALREADY_QUEUED);
            break;
        case ACT_QUEUE_OPEN:
            queueScroll = 0;
            changeView(VIEW_QUEUE);
            break;
        case ACT_QUEUE_START:
            runQueue();
            break;
        case ACT_QUEUE_EMPTY:
            queueClear();
            changeView(VIEW_LIST);
            break;
        case ACT_UPDATE_ALL:
            for (int i = 0; i < gameCount; i++)
                if (games[i].state == GAME_UPDATE)
                    queueAdd(games[i].id);
            if (!queueCount())
            {
                notify(STR_UP_TO_DATE);
                break;
            }
            profileUnlock(ACH_UPDATE_ALL);
            runQueue();
            break;
        case ACT_GIFTS:
            showGift(queueNextDone(-1));
            break;
        case ACT_GIFT_NEXT:
            showGift(queueNextDone(giftCursor));
            break;
        case ACT_SYSTEM:
            openSystem();
            break;
        case ACT_REFRESH:
            systemMeasure(&systemInfo);
            break;
        case ACT_PROFILE:
            changeView(VIEW_PROFILE);
            break;
        case ACT_RENAME:
            openKeyboard(INPUT_NAME, STR_RENAME, profileName(), KEYBOARD_TEXT, PROFILE_NAME_SIZE - 1);
            break;
        case ACT_SEND:
            offerCount = sdReady ? d2dListFiles(offers) : 0;
            offerSelected = offerScroll = 0;
            changeView(VIEW_SEND);
            break;
        case ACT_SEND_PICK:
        case ACT_SEARCH_PEERS:
            if (offerCount)
                searchPeers();
            break;
        case ACT_MANUAL_PEER:
            openKeyboard(INPUT_PEER, STR_MANUAL_IP, peerCount ? peers[0].address : "192.168.", KEYBOARD_URL, 15);
            break;
        case ACT_PEER_0:
        case ACT_PEER_1:
        case ACT_PEER_2:
        case ACT_PEER_3:
            sendOffer(peers[action - ACT_PEER_0].address);
            break;
        case ACT_UTILS:
            openUtilities();
            break;
        case ACT_SAVES:
            selectTool();
            savesFind(toolFile, &saves);
            changeView(VIEW_SAVES);
            break;
        case ACT_SAVE_BACKUP:
            notify(savesBackup(&saves) ? STR_DONE : STR_WRITE_ERROR);
            savesFind(toolFile, &saves);
            focus = 0;
            break;
        case ACT_SAVE_RESTORE:
        case ACT_SAVE_DROP:
            saveChoice = action;
            changeView(VIEW_SAVES_CONFIRM);
            break;
        case ACT_SAVE_CONFIRM:
        {
            bool ok = saveChoice == ACT_SAVE_RESTORE ? savesRestore(&saves) : remove(saves.backup) == 0;
            savesFind(toolFile, &saves);
            changeView(VIEW_SAVES);
            notify(ok ? STR_DONE : STR_WRITE_ERROR);
            break;
        }
        case ACT_VERIFY:
            selectTool();
            if (toolGame >= 0)
                verify();
            break;
        case ACT_REPAIR:
            searchQuery[0] = tagFilter[0] = '\0';
            setTab(0);
            for (int i = 0; i < visibleCount; i++)
                if (visible[i] == toolGame)
                    selected = i;
            scroll = selected < ROWS ? 0 : selected - ROWS + 1;
            changeView(VIEW_DETAIL);
            run(ACT_PRIMARY);
            break;
        case ACT_ROLLBACK:
            rollbackReturn = view;
            changeView(VIEW_ROLLBACK);
            break;
        case ACT_ROLLBACK_CONFIRM:
        {
            if (rollbackApply())
            {
                profileFlush();
                libraryLaunch(BOOT_PATH);
                restoreServices();
                notify(STR_ROLLED_BACK);
            }
            else
                notify(STR_WRITE_ERROR);
            if (rollbackReturn == VIEW_SYSTEM)
                openSystem();
            else
                openUtilities();
            break;
        }
        case ACT_STORAGE:
            usageMeasure(&usage);
            changeView(VIEW_STORAGE);
            break;
        case ACT_RECEIVE:
            receive();
            break;
        case ACT_PLAY_RECEIVED:
            play(received.name);
            break;
        case ACT_FORCE:
            changeView(batteryReturn);
            batteryAccepted = true;
            run(pendingAction);
            batteryAccepted = false;
            break;
        case ACT_RELOAD:
            transfer(false);
            break;
        case ACT_LIBRARY:
            rescan();
            librarySelected = libraryScroll = libraryPixels = carouselPixels = 0;
            arrange();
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
        case ACT_ACCENT:
            settings.accent = (settings.accent + 1) % 5;
            applyTheme();
            sfxNote(settings.accent, settings.sound);
            if (!sdReady || !storageSaveSettings())
                notify(STR_WRITE_ERROR);
            break;
        case ACT_REMOVE:
            changeView(VIEW_ERASE);
            break;
        case ACT_KEEP_SAVE:
        case ACT_ERASE_SAVE:
            removeGame(action == ACT_ERASE_SAVE);
            break;
        case ACT_MUSIC:
        case ACT_STYLE:
            if (action == ACT_MUSIC)
                sfxMusic(settings.music = (settings.music + 1) % 4);
            else
                settings.carousel = !settings.carousel;
            if (!sdReady || !storageSaveSettings())
                notify(STR_WRITE_ERROR);
            break;
        case ACT_SOUND_HUB:
        case ACT_THEME:
            if (action == ACT_THEME)
                settings.themeMode = (settings.themeMode + 1) % THEME_COUNT;
            else
                {
                settings.sound = (settings.sound + 1) % 4;
                sfxPlay(SFX_DONE, settings.sound);
            }
            applyTheme();
            if (!sdReady || !storageSaveSettings())
                notify(STR_WRITE_ERROR);
            break;
        case ACT_RETRY:
            transfer(downloading);
            break;
        case ACT_SETTINGS:
            settingsReturn = view;
            changeView(VIEW_SETTINGS);
            break;
        case ACT_PRIMARY:
            transfer(true);
            break;
        case ACT_DELETE:
            changeView(VIEW_CONFIRM);
            break;
        case ACT_BACK:
            if (view == VIEW_BATTERY)
                changeView(batteryReturn);
            else if (view == VIEW_UTILS || view == VIEW_SOURCES)
                changeView(VIEW_SETTINGS);
            else if (view == VIEW_SOURCE_DELETE)
                showSources();
            else if (view == VIEW_SYSTEM || view == VIEW_PROFILE)
                changeView(VIEW_SETTINGS);
            else if (view == VIEW_SEND)
                openUtilities();
            else if (view == VIEW_POWER)
                changeView(powerReturn);
            else if (view == VIEW_PEERS)
                changeView(VIEW_SEND);
            else if (view == VIEW_QUEUE)
                changeView(VIEW_LIST);
            else if (view == VIEW_SUMMARY)
            {
                queueClear();
                changeView(VIEW_LIST);
            }
            else if (view == VIEW_SAVES || view == VIEW_REPAIR)
                changeView(toolReturn);
            else if (view == VIEW_SAVES_CONFIRM)
                changeView(VIEW_SAVES);
            else if (view == VIEW_ROLLBACK && rollbackReturn == VIEW_SYSTEM)
                openSystem();
            else if (view == VIEW_ROLLBACK || view == VIEW_STORAGE || view == VIEW_RECEIVED)
                openUtilities();
            else if (view == VIEW_SHEET)
                changeView(sheetReturn);
            else if (view == VIEW_ERASE)
                changeView(VIEW_SHEET);
            else if (view == VIEW_SETTINGS)
                changeView(settingsReturn);
            else if (view == VIEW_LIST || view == VIEW_LIBRARY)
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
                {
                settings.sound = (settings.sound + 1) % 4;
                sfxPlay(SFX_DONE, settings.sound);
            }
            i18nSetLanguage(settings.language);
            if (!sdReady || !storageSaveSettings())
                notify(STR_WRITE_ERROR);
            break;
        case ACT_CLEAR:
            storageClearCache();
            artReset();
            usageMeasure(&usage);
            notify(STR_CACHE_CLEARED);
            break;
    }
}

static void moveSelection(int step)
{
    if (!visibleCount)
        return;
    sfxPlay(SFX_MOVE, settings.sound);
    if (selected + step < 0 || selected + step >= visibleCount)
        listPixels += step * 14;
    else
        selected += step;
    if (selected < scroll)
        scroll = selected;
    if (selected >= scroll + ROWS)
        scroll = selected - ROWS + 1;
}

static void tap(int x, int y)
{
    Button list[MAX_BUTTONS];
    int count = buttons(list);
    for (int i = 0; i < count; i++)
        if (x >= list[i].x && x < list[i].x + list[i].width && y >= list[i].y && y < list[i].y + list[i].height)
        {
            run(list[i].action);
            return;
        }
    if (view == VIEW_LIBRARY && settings.carousel)
    {
        if (y > 100 || !shelfCount)
            return;
        int step = x < 20 ? -1 : x > 236 ? 1 : (x - 128 + (x < 128 ? -36 : 36)) / 72;
        int next = librarySelected + step;
        if (!step)
            play(entryAt(librarySelected)->file);
        else if (next >= 0 && next < shelfCount)
        {
            librarySelected = next;
            sfxPlay(SFX_MOVE, settings.sound);
        }
        return;
    }
    if (view == VIEW_LIBRARY && y >= 6 && y < 166 && libraryScroll + (y - 6) / 32 < shelfCount)
    {
        librarySelected = libraryScroll + (y - 6) / 32;
        play(entryAt(librarySelected)->file);
        return;
    }
    int offer = offerScroll + (y - 20) / PICK_ROW_HEIGHT;
    if (view == VIEW_SEND && y >= 20 && y < 20 + PICK_ROWS * PICK_ROW_HEIGHT && offer < offerCount)
    {
        offerSelected = offer;
        sfxPlay(SFX_MOVE, settings.sound);
        return;
    }
    int row = sourceScroll + (y - 4) / SOURCE_ROW_HEIGHT;
    if (view == VIEW_SOURCES && y >= 4 && y < 4 + SOURCE_ROWS * SOURCE_ROW_HEIGHT && row < sourcesCount())
    {
        sourceSelected = row;
        sfxPlay(SFX_MOVE, settings.sound);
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
    sdReady = storageInit();
    swiWaitForVBlank();
    scanKeys();
    if (sdReady && (keysHeld() & KEY_SELECT))
        libraryLaunch(TWILIGHT_PATH);
    setCpuClock(true);
    gfxInit();
    if (sdReady)
    {
        storageLoadSettings();
        sourcesLoad();
        collectionLoad();
        profileLoad();
        profileFinishSession();
    }
    ambientUpdate(true);
    applyTheme();
    pmSetSleepAllowed(false);
    i18nSetLanguage(settings.language);
    irqSet(IRQ_VBLANK, vblank);
    sfxMute(settings.mute);
    sfxInit();
    if (sdReady)
    {
        storageLoadCatalog();
        rescan();
    }
    keysSetRepeat(20, 5);
    sfxPlay(SFX_DONE, settings.sound);
    char welcome[48];
    snprintf(welcome, sizeof(welcome), "%s, %s", tr(STR_HELLO), profileName());
    for (int step = 0; step < 60; step++)
    {
        scanKeys();
        if (keysDown())
        {
            swallowInput = true;
            break;
        }
        setBrightness(3, step > 48 ? -(step - 48) : 0);
        int drop = step < 12 ? (12 - step) * (12 - step) / 2 : step < 18 ? -(3 - abs(step - 15)) * 2 : 0;
        for (int screen = 0; screen < 2; screen++)
        {
            gfxTarget(screen);
            gfxBackground(step * 6);
        }
        gfxTarget(SCREEN_TOP);
        gfxButton(88, 74 - drop, 80, 40, BLUE, false);
        gfxBold(110, 89 - drop, "GNShop", WHITE, 60);
        gfxText(128 - gfxTextWidth(welcome) / 2, 132, welcome, INK, 200);
        gfxPresent(3);
    }
    setBrightness(3, 0);
    sfxScene(ambientNow()->night ? TRACK_NIGHT : TRACK_DAY);
    sfxMusic(settings.music);
    changeView(VIEW_HOME);
    lastInput = frameCount;
    if (festiveToday())
        confettiStart();
    if (APP_BUILD > settings.celebrated)
    {
        settings.celebrated = APP_BUILD;
        if (sdReady)
            storageSaveSettings();
        confettiStart();
        notify(STR_UPDATED);
    }

    while (pmMainLoop())
    {
        if (ambientUpdate(false))
            applyTheme();
        if (view == VIEW_LIST || view == VIEW_DETAIL)
            storeScene = true;
        else if (view == VIEW_HOME || view == VIEW_LIBRARY)
            storeScene = false;
        sfxScene(storeScene ? TRACK_STORE : ambientNow()->night ? TRACK_NIGHT : TRACK_DAY);
        if (!saverActive)
            render();
        if (powerPending)
        {
            powerPending = false;
            openPower();
        }
        if (messageFrames > 0)
            messageFrames--;
        Achievement earned;
        if (!messageFrames && view != VIEW_KEYBOARD && view != VIEW_BUSY && profileNextToast(&earned))
        {
            notify(STR_ACH_DOWNLOAD + earned);
            sfxPlay(SFX_CHIME, settings.sound);
        }
        profileFlush();

        scanKeys();
        u32 down = keysDown();
        u32 repeat = keysDownRepeat();

        if (keysHeld() & KEY_LID)
        {
            sfxMusic(false);
            sfxPlay(SFX_CHIME, settings.sound);
            for (int i = 0; i < 24; i++)
                swiWaitForVBlank();
            powerOff(PM_BACKLIGHT_TOP | PM_BACKLIGHT_BOTTOM);
            do
            {
                swiWaitForVBlank();
                scanKeys();
            } while (pmMainLoop() && (keysHeld() & KEY_LID));
            powerOn(PM_BACKLIGHT_TOP | PM_BACKLIGHT_BOTTOM);
            sfxPlay(SFX_CONFIRM, settings.sound);
            sfxMusic(settings.music);
            ambientUpdate(true);
            applyTheme();
            saverActive = false;
            swallowInput = true;
            lastInput = frameCount;
            continue;
        }

        if (saverActive)
        {
            if (down || keysHeld())
            {
                saverActive = false;
                powerOn(PM_BACKLIGHT_TOP | PM_BACKLIGHT_BOTTOM);
                swallowInput = true;
                lastInput = frameCount;
            }
            else
            {
                artFrame();
                sfxUpdate();
                saverDraw(settings.saverStyle);
            }
            continue;
        }

        static const unsigned idle[4] = { 0, 60 * 60, 120 * 60, 300 * 60 };
        if (down || keysHeld())
            lastInput = frameCount;
        else if (settings.saverDelay && view != VIEW_KEYBOARD && view != VIEW_GIFT && frameCount - lastInput > idle[settings.saverDelay])
        {
            saverActive = true;
            setBrightness(3, 0);
            if (settings.saverStyle == SAVER_BLACK)
                powerOff(PM_BACKLIGHT_BOTTOM);
            continue;
        }

        if (down & KEY_X)
            showFps = !showFps;

        if (swallowInput)
        {
            swallowInput = keysHeld() & (KEY_TOUCH | KEY_A | KEY_B | KEY_START | KEY_SELECT);
            continue;
        }

        if (view == VIEW_KEYBOARD)
        {
            KeyboardResult result = keyboardInput(down, repeat);
            if (result != KEYBOARD_EDITING)
            {
                sfxPlay(result == KEYBOARD_ACCEPTED ? SFX_CONFIRM : SFX_BACK, settings.sound);
                swallowInput = true;
                finishInput(result == KEYBOARD_ACCEPTED);
            }
            else if (down & (KEY_TOUCH | KEY_B))
                sfxPlay(SFX_MOVE, settings.sound);
            continue;
        }

        if (down & KEY_SELECT)
        {
            if (view == VIEW_POWER)
                run(ACT_BACK);
            else if (view != VIEW_BUSY)
                openPower();
            continue;
        }

        if ((keysHeld() & KEY_TOUCH) && !(view == VIEW_GIFT && !giftRevealed()))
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
        if ((keysUp() & KEY_TOUCH) && !(view == VIEW_GIFT && !giftRevealed()))
        {
            int swipe = touch.px - startX;
            if (view == VIEW_LIBRARY && settings.carousel && abs(swipe) > 16 && shelfCount)
            {
                int next = librarySelected - (swipe / 56 ? swipe / 56 : swipe > 0 ? 1 : -1);
                librarySelected = next < 0 ? 0 : next >= shelfCount ? shelfCount - 1 : next;
                sfxPlay(SFX_MOVE, settings.sound);
            }
            else if (!dragging)
                tap(touch.px, touch.py);
            continue;
        }

        if ((down & KEY_Y) && (view == VIEW_LIBRARY || view == VIEW_LIST))
        {
            openSheet();
            continue;
        }
        if (view == VIEW_SHEET && (repeat & KEY_UP) && sheetScroll > 0)
            sheetScroll--;
        if (view == VIEW_SHEET && (repeat & KEY_DOWN))
            sheetScroll++;

        if (view == VIEW_LIBRARY)
        {
            if (down & (KEY_L | KEY_R))
                run(down & KEY_L ? ACT_SHELF_FILTER : ACT_SHELF_SORT);
            if (libraryCount && (repeat & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)))
                {
                int step = repeat & (KEY_UP | KEY_LEFT) ? -1 : 1;
                if (librarySelected + step < 0 || librarySelected + step >= shelfCount)
                {
                    libraryPixels += step * 14;
                    carouselPixels += step * 20;
                }
                else
                    librarySelected += step;
            }
            if (libraryCount && (repeat & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)))
                sfxPlay(SFX_MOVE, settings.sound);
            if (librarySelected < libraryScroll)
                libraryScroll = librarySelected;
            if (librarySelected >= libraryScroll + 5)
                libraryScroll = librarySelected - 4;
            if (down & KEY_START)
                launchTwilight();
            if (down & KEY_B)
                run(ACT_BACK);
            else if ((down & KEY_A) && librarySelected < shelfCount)
                play(entryAt(librarySelected)->file);
        }
        else if (view == VIEW_SEND || view == VIEW_QUEUE)
        {
            if (view == VIEW_SEND && offerCount && (repeat & (KEY_UP | KEY_DOWN)))
            {
                int next = offerSelected + (repeat & KEY_UP ? -1 : 1);
                if (next >= 0 && next < offerCount)
                    offerSelected = next;
                if (offerSelected < offerScroll)
                    offerScroll = offerSelected;
                if (offerSelected >= offerScroll + PICK_ROWS)
                    offerScroll = offerSelected - PICK_ROWS + 1;
                sfxPlay(SFX_MOVE, settings.sound);
            }
            if (view == VIEW_QUEUE && (repeat & KEY_UP) && queueScroll > 0)
                queueScroll--;
            if (view == VIEW_QUEUE && (repeat & KEY_DOWN) && queueScroll + PICK_ROWS < queueCount())
                queueScroll++;
            if (down & KEY_B)
                run(ACT_BACK);
            else if (down & KEY_A)
                run(view == VIEW_SEND ? ACT_SEND_PICK : ACT_QUEUE_START);
        }
        else if (view == VIEW_SOURCES)
        {
            if (repeat & (KEY_UP | KEY_DOWN))
            {
                int next = sourceSelected + (repeat & KEY_UP ? -1 : 1);
                if (next >= 0 && next < sourcesCount())
                {
                    sourceSelected = next;
                    sfxPlay(SFX_MOVE, settings.sound);
                }
                if (sourceSelected < sourceScroll)
                    sourceScroll = sourceSelected;
                if (sourceSelected >= sourceScroll + SOURCE_ROWS)
                    sourceScroll = sourceSelected - SOURCE_ROWS + 1;
            }
            if (down & KEY_B)
                run(ACT_BACK);
            else if (down & KEY_A)
                run(ACT_SOURCE_USE);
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
            if ((down & KEY_A) && current())
                changeView(VIEW_DETAIL);
        }
        else
        {
            Button list[MAX_BUTTONS];
            int count = buttons(list);
            if (down & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT))
                sfxPlay(SFX_MOVE, settings.sound);
            if (view == VIEW_GIFT && !giftRevealed())
            {
                touchPosition point = { 0 };
                if (down & KEY_TOUCH)
                    touchRead(&point);
                if ((down & KEY_A) || ((down & KEY_TOUCH) && giftHit(point.px, point.py)))
                {
                    giftOpen();
                    profileUnlock(ACH_GIFT);
                }
                continue;
            }
            if (view == VIEW_DETAIL && (down & (KEY_L | KEY_R)))
            {
                run(down & KEY_L ? ACT_SHOT_PREVIOUS : ACT_SHOT_NEXT);
                continue;
            }
            if (view == VIEW_SETTINGS && (down & (KEY_L | KEY_R)))
            {
                int page = (settingsPage + (down & KEY_R ? 1 : 2)) % 3;
                run(page == 0 ? ACT_PAGE_GENERAL : page == 1 ? ACT_PAGE_SCREEN : ACT_PAGE_SYSTEM);
                continue;
            }
            if (down & (KEY_UP | KEY_LEFT))
                focus = (focus + count - 1) % count;
            if (down & (KEY_DOWN | KEY_RIGHT))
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
