#ifndef __LINE_PAINTER_H__
#define __LINE_PAINTER_H__
#pragma once

#include <QFont>
#include <QList>
#include <QRectF>
#include <QString>

#include "DiffModel.h"

class CDiffDocument;
class QPainter;

// TortoiseGitMerge shows tabs with the tab size 4 by default.
constexpr int TAB_SIZE = 4;

// Space between the line number column and the text.
constexpr double TEXT_MARGIN = 4.0;

// Paints rows of a diff view or of the line diff bar: the line number column with the line mark, and the text of a line with
// the backgrounds of the inline diff, of the marked word and of the selection, the syntax colours and the white space marks.
class CLinePainter final
{
// Construction
public:
    CLinePainter(QPainter &painter, const CDiffDocument &doc);

// Operations
public:
    // The line number column of a row: the line mark of TortoiseGitMerge ("-" removed, "+" added, "~" ignored difference) and the number.
    void PaintGutter(const QRectF &rect, int nLine, EDiffState nState) const;
    // The marker of collapsed equal lines.
    void PaintMarker(const QRectF &rect, double dTextX, int nHidden) const;
    // The text of line nLine of file nSide from x dTextX (column 0) in the row at dTop. bInline: the row shows its inline diff.
    // A selection that ends after the last character also covers the line end.
    void PaintText(double dTextX, double dTop, int nSide, int nLine, const CDiffRow &row, bool bInline, const CTextRange &selection) const;

// Attributes
private:
    QPainter &m_painter;
    const CDiffDocument &m_doc;
    const double m_dRowHeight;
    const double m_dCharWidth;
    const double m_dAscent;
    QFont m_fonts[4];  // normal, bold, italic, bold and italic
};

namespace line_columns
{
    // The column of each character of sText with tabs of TAB_SIZE, and at the end the number of columns of the line.
    QList<int> Columns(const QString &sText);
    // The character border nearest to column dColumn.
    int CharAt(const QString &sText, double dColumn);
}

#endif
