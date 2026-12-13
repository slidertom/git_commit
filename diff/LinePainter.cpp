#include "LinePainter.h"

#include <QFontMetricsF>
#include <QPainter>

#include "DiffDocument.h"

CLinePainter::CLinePainter(QPainter &painter, const CDiffDocument &doc)
    : m_painter(painter)
    , m_doc(doc)
    , m_dRowHeight(doc.RowHeight())
    , m_dCharWidth(doc.CharWidth())
    , m_dAscent(QFontMetricsF(doc.m_font).ascent())
{
    for (int i = 0; i < 4; ++i)
    {
        m_fonts[i] = doc.m_font;
        m_fonts[i].setBold((i & 1) != 0);
        m_fonts[i].setItalic((i & 2) != 0);
    }
}

void CLinePainter::PaintGutter(const QRectF &rect, int nLine, EDiffState nState) const
{
    m_painter.fillRect(rect, m_doc.m_colors.m_gutter);
    if ( nLine < 0 )
    {
        return;
    }
    const double dBaseline = rect.top() + m_dAscent;
    m_painter.setFont(m_fonts[0]);
    m_painter.setPen(m_doc.m_colors.m_text);
    switch ( nState )
    {
    case EDiffState::Removed:
        m_painter.drawText(QPointF(rect.left() + m_dCharWidth * 0.5, dBaseline), QStringLiteral("-"));
        break;
    case EDiffState::Added:
        m_painter.drawText(QPointF(rect.left() + m_dCharWidth * 0.5, dBaseline), QStringLiteral("+"));
        break;
    case EDiffState::Ignored:
        m_painter.drawText(QPointF(rect.left() + m_dCharWidth * 0.5, dBaseline), QStringLiteral("~"));
        break;
    case EDiffState::Normal:
    case EDiffState::Empty:
        break;
    }
    const QString sNumber = QString::number(nLine + 1);
    m_painter.drawText(QPointF(rect.right() - (sNumber.size() + 1) * m_dCharWidth, dBaseline), sNumber);
}

void CLinePainter::PaintMarker(const QRectF &rect, double dTextX, int nHidden) const
{
    m_painter.fillRect(rect, m_doc.m_colors.m_gutter);
    m_painter.setFont(m_fonts[0]);
    m_painter.setPen(m_doc.m_colors.m_whitespace);
    m_painter.drawText(QPointF(dTextX, rect.top() + m_dAscent), QStringLiteral("{... %1 equal lines ...}").arg(nHidden));
}

void CLinePainter::PaintText(double dTextX, double dTop, int nSide, int nLine, const CDiffRow &row, bool bInline, const CTextRange &selection) const
{
    const QString &sText = m_doc.m_files[nSide].m_lines[nLine];
    const QList<int> columns = line_columns::Columns(sText);
    auto x = [&](qsizetype nChar) { return dTextX + columns[std::min(nChar, sText.size())] * m_dCharWidth; };
    auto fill = [&](const CTextRange &range, const QColor &color)
    {
        const double dLeft = x(range.m_nStart);
        m_painter.fillRect(QRectF(dLeft, dTop, x(qsizetype(range.m_nStart) + range.m_nLength) - dLeft, m_dRowHeight), color);
    };

    const bool bShowInline = bInline && m_doc.m_bInline && row.m_bInline;
    if ( bShowInline )
    {
        fill({0, int(sText.size())}, m_doc.m_colors.m_modified);
        for (const CTextRange &range : row.m_inline[nSide])
        {
            fill(range, nSide == 0 ? m_doc.m_colors.m_inlineRemoved : m_doc.m_colors.m_inlineAdded);
        }
    }
    for (const CTextRange &range : m_doc.MarkRanges(sText))
    {
        fill(range, m_doc.m_colors.m_mark);
    }
    if ( selection.m_nLength > 0 )
    {
        fill(selection, m_doc.m_colors.m_selection);
        if ( qsizetype(selection.m_nStart) + selection.m_nLength > sText.size() )
        {
            m_painter.fillRect(QRectF(x(sText.size()), dTop, m_dCharWidth, m_dRowHeight), m_doc.m_colors.m_selection);
        }
    }

    // The syntax run of each character; -1 for the normal text.
    const QList<CFormatRun> &runs = m_doc.m_syntax[nSide][nLine];
    QList<int> formats(sText.size(), -1);
    if ( m_doc.m_bSyntax )
    {
        for (qsizetype k = 0; k < runs.size(); ++k)
        {
            const qsizetype nEnd = std::min(qsizetype(runs[k].m_nStart) + runs[k].m_nLength, sText.size());
            for (qsizetype c = runs[k].m_nStart; c < nEnd; ++c)
            {
                formats[c] = int(k);
            }
        }
    }
    // The changed characters of the inline diff have the normal text colour, as in TortoiseGitMerge: a syntax colour (a grey
    // comment) is hard to read on the dark background of a removed character.
    if ( bShowInline )
    {
        for (const CTextRange &range : row.m_inline[nSide])
        {
            std::fill(formats.begin() + range.m_nStart, formats.begin() + range.m_nStart + range.m_nLength, -1);
        }
    }

    const double dBaseline = dTop + m_dAscent;
    auto isSpace = [](QChar c) { return c == QLatin1Char(' ') || c == QLatin1Char('\t'); };
    qsizetype i = 0;
    while ( i < sText.size() )
    {
        if ( isSpace(sText[i]) )
        {
            // The white space marks of TortoiseGitMerge: a dot for a space, an arrow for a tab.
            if ( m_doc.m_bShowWhitespace )
            {
                m_painter.setFont(m_fonts[0]);
                m_painter.setPen(m_doc.m_colors.m_whitespace);
                m_painter.drawText(QPointF(x(i), dBaseline), sText[i] == QLatin1Char(' ') ? QStringLiteral("·") : QStringLiteral("→"));
            }
            ++i;
            continue;
        }
        qsizetype nEnd = i + 1;
        while ( nEnd < sText.size() && !isSpace(sText[nEnd]) && formats[nEnd] == formats[i] )
        {
            ++nEnd;
        }
        QColor color = m_doc.m_colors.m_text;
        int nFont = 0;
        if ( formats[i] >= 0 )
        {
            const CFormatRun &run = runs[formats[i]];
            color = run.m_color.isValid() ? run.m_color : color;
            nFont = (run.m_bBold ? 1 : 0) | (run.m_bItalic ? 2 : 0);
        }
        m_painter.setFont(m_fonts[nFont]);
        m_painter.setPen(color);
        m_painter.drawText(QPointF(x(i), dBaseline), sText.mid(i, nEnd - i));
        i = nEnd;
    }

    const EEol nEol = m_doc.m_files[nSide].m_eols[nLine];
    if ( m_doc.m_bShowWhitespace && nEol != EEol::None )
    {
        m_painter.setFont(m_fonts[0]);
        m_painter.setPen(m_doc.m_colors.m_whitespace);
        m_painter.drawText(QPointF(x(sText.size()), dBaseline), nEol == EEol::CRLF ? QStringLiteral("↵") : QStringLiteral("↓"));
    }
}

QList<int> line_columns::Columns(const QString &sText)
{
    QList<int> columns;
    columns.reserve(sText.size() + 1);
    int nColumn = 0;
    for (const QChar c : sText)
    {
        columns << nColumn;
        nColumn = c == QLatin1Char('\t') ? (nColumn / TAB_SIZE + 1) * TAB_SIZE : nColumn + 1;
    }
    columns << nColumn;
    return columns;
}

int line_columns::CharAt(const QString &sText, double dColumn)
{
    const QList<int> columns = Columns(sText);
    for (qsizetype i = 0; i < sText.size(); ++i)
    {
        if ( dColumn < (columns[i] + columns[i + 1]) / 2.0 )
        {
            return int(i);
        }
    }
    return int(sText.size());
}
