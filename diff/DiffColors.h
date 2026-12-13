#ifndef __DIFF_COLORS_H__
#define __DIFF_COLORS_H__
#pragma once

#include <QColor>

#include "DiffModel.h"

class QPalette;

// The colours of TortoiseGitMerge (src/TortoiseMerge/DiffColors.h of TortoiseGit) for a light or a dark window.
class CDiffColors final
{
// Construction
public:
    explicit CDiffColors(const QPalette &palette);

// Attributes
public:
    bool m_bDark {false};
    QColor m_normal;
    QColor m_text;
    QColor m_removed;
    QColor m_added;
    QColor m_empty;
    QColor m_modified;       // equal characters of a line with an inline diff
    QColor m_inlineRemoved;
    QColor m_inlineAdded;
    QColor m_gutter;
    QColor m_whitespace;     // white space marks, line ends and the markers of collapsed lines
    QColor m_selection;
    QColor m_mark;           // the places of the marked word

// Operations
public:
    // Background of a line in this state.
    QColor Background(EDiffState nState) const;
};

#endif
