#include "DiffColors.h"

#include <QPalette>

CDiffColors::CDiffColors(const QPalette &palette)
    : m_bDark(palette.color(QPalette::Base).lightness() < 128)
    , m_normal(palette.color(QPalette::Base))
    , m_text(palette.color(QPalette::Text))
    , m_removed(m_bDark ? QColor(83, 66, 33) : QColor(255, 200, 100))
    , m_added(m_bDark ? QColor(83, 83, 0) : QColor(255, 255, 0))
    , m_empty(m_bDark ? QColor(66, 66, 66) : QColor(200, 200, 200))
    , m_modified(m_bDark ? QColor(80, 80, 103) : QColor(220, 220, 255))
    , m_inlineRemoved(m_bDark ? QColor(100, 40, 40) : QColor(200, 100, 100))
    , m_inlineAdded(m_bDark ? QColor(120, 120, 50) : QColor(255, 255, 150))
    , m_gutter(palette.color(QPalette::Window))
    , m_whitespace(palette.color(QPalette::PlaceholderText))
    , m_selection(palette.color(QPalette::Highlight))
    , m_mark(palette.color(QPalette::Highlight))
{
    m_selection.setAlpha(110);
    m_mark.setAlpha(50);
}

QColor CDiffColors::Background(EDiffState nState) const
{
    switch ( nState )
    {
    case EDiffState::Removed:
        return m_removed;
    case EDiffState::Added:
        return m_added;
    case EDiffState::Empty:
        return m_empty;
    case EDiffState::Normal:
    case EDiffState::Ignored:
        break;
    }
    return m_normal;
}
