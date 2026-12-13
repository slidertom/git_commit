#include "DiffDocument.h"

#include <cmath>

#include <QFontDatabase>
#include <QFontInfo>
#include <QFontMetricsF>

CDiffDocument::CDiffDocument(const QPalette &palette)
    : m_colors(palette)
    , m_font(QFontDatabase::systemFont(QFontDatabase::FixedFont))
{
    // The views put each character in its column: they need a fixed-pitch font. Without a desktop theme (a plain window
    // manager, the Qt platforms vnc and offscreen) the fixed font of the system is the normal proportional font.
    if ( !QFontInfo(m_font).fixedPitch() )
    {
        m_font.setFamily(QStringLiteral("monospace"));
        m_font.setStyleHint(QFont::TypeWriter);
    }
}

double CDiffDocument::RowHeight() const
{
    return std::ceil(QFontMetricsF(m_font).height());
}

double CDiffDocument::CharWidth() const
{
    return QFontMetricsF(m_font).horizontalAdvance(QLatin1Char('M'));
}

double CDiffDocument::GutterWidth() const
{
    const qsizetype nLines = std::max(m_files[0].m_lines.size(), m_files[1].m_lines.size());
    // The line mark, a space, the digits and a space.
    return (QString::number(nLines).size() + 3) * CharWidth();
}

int CDiffDocument::Side(const CViewRow &row, int nViewSide) const
{
    return row.m_nSide >= 0 ? row.m_nSide : nViewSide;
}

int CDiffDocument::Line(const CViewRow &row, int nViewSide) const
{
    return row.m_nHidden > 0 ? -1 : m_model.m_rows[row.m_nRow].m_nLine[Side(row, nViewSide)];
}

QString CDiffDocument::Text(const CViewRow &row, int nViewSide) const
{
    const int nLine = Line(row, nViewSide);
    return nLine < 0 ? QString() : m_files[Side(row, nViewSide)].m_lines[nLine];
}

std::pair<CTextPos, CTextPos> CDiffDocument::Selection() const
{
    const bool bAnchorFirst = m_anchor.m_nRow < m_caret.m_nRow || (m_anchor.m_nRow == m_caret.m_nRow && m_anchor.m_nChar <= m_caret.m_nChar);
    return bAnchorFirst ? std::pair(m_anchor, m_caret) : std::pair(m_caret, m_anchor);
}

QList<CTextRange> CDiffDocument::MarkRanges(const QString &sText) const
{
    QList<CTextRange> ranges;
    if ( m_sMarkWord.isEmpty() )
    {
        return ranges;
    }
    for (qsizetype nPos = sText.indexOf(m_sMarkWord); nPos >= 0; nPos = sText.indexOf(m_sMarkWord, nPos + 1))
    {
        if ( diff_text::IsWholeWord(sText, nPos, m_sMarkWord.size()) )
        {
            ranges << CTextRange{int(nPos), int(m_sMarkWord.size())};
        }
    }
    return ranges;
}
