#ifndef __DIFF_WINDOW_H__
#define __DIFF_WINDOW_H__
#pragma once

#include <QString>

class QWidget;

namespace diff_window
{
    // Opens a window with the text of a unified diff, with a colour for each type of line.
    void Show(const QString &sTitle, const QString &sDiff, QWidget &parent);
}

#endif
