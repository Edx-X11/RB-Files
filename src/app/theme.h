// RB-Files: E_DX Rose for the window: the stylesheet, Qt's palette and line icons drawn in the
// text colour, so they suit Rose and Rose Dawn alike. (MIT)
#pragma once

#include "palette.h"

#include <QColor>
#include <QIcon>
#include <QString>

namespace rbfiles {

bool systemIsDark();
const Palette &themePalette(const QString &setting);   // "auto", "rose" or "dawn"
QColor qcolor(Rgb c, int alpha = 255);
QString styleSheetFor(const Palette &p);
void applyQtPalette(const Palette &p);

// back, forward, up, refresh, grid, list, search, terminal, new-folder, info, hidden, trash, menu
QIcon glyphIcon(const QString &name, const Palette &p);

// Uses the bundled RBiPlane (Rose) or RBiPlane-Dawn icons, falling back to the system's.
void useIconTheme(const Palette &p);

} // namespace rbfiles
