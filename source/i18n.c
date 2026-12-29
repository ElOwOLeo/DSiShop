#include <nds.h>

#include "i18n.h"

#define STRING_PAIR(id, es, en) { es, en },
static const char *const table[STR_COUNT][2] = { STRINGS(STRING_PAIR) };
static int column = 0;

void i18nSetLanguage(Language language)
{
    if (language == LANG_AUTO)
        column = PersonalData->language == 1 ? 1 : 0;
    else
        column = language == LANG_EN ? 1 : 0;
}

const char *tr(StringId id)
{
    return table[id][column];
}
