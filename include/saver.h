#pragma once

typedef enum { SAVER_BLACK, SAVER_STARS, SAVER_ICONS, SAVER_STYLES } SaverStyle;

void saverDraw(SaverStyle style);
void irisClose(void);
