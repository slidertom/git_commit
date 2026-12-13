#include "LineDiffBar.h"

#include <QPainter>

#include "DiffDocument.h"
#include "LinePainter.h"

CLineDiffBar::CLineDiffBar(const CDiffDocument &doc, QWidget &parent)
    : QWidget(&parent)
    , m_doc(doc)
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    setFixedHeight(int(2 * doc.RowHeight()) + 2);
}

void CLineDiffBar::SetRow(int nViewRow)
{
    m_nRow = nViewRow;
    update();
}

void CLineDiffBar::SetScrollX(int nX)
{
    m_nScrollX = nX;
    update();
}

void CLineDiffBar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), m_doc.m_colors.m_gutter);
    // Two empty files: an added empty file has no rows.
    if ( m_nRow >= m_doc.m_rows.size() || m_doc.m_rows[m_nRow].m_nHidden > 0 )
    {
        return;
    }
    const CLinePainter line(painter, m_doc);
    const double dRow = m_doc.RowHeight();
    const double dGutter = m_doc.GutterWidth();
    const CDiffRow &row = m_doc.m_model.m_rows[m_doc.m_rows[m_nRow].m_nRow];
    for (int nSide = 0; nSide < 2; ++nSide)
    {
        const double dTop = 1 + nSide * dRow;
        const int nLine = row.m_nLine[nSide];
        painter.fillRect(QRectF(dGutter, dTop, width() - dGutter, dRow), m_doc.m_colors.Background(row.m_nState[nSide]));
        line.PaintGutter(QRectF(0, dTop, dGutter, dRow), nLine, row.m_nState[nSide]);
        if ( nLine < 0 )
        {
            continue;
        }
        painter.save();
        painter.setClipRect(QRectF(dGutter, dTop, width() - dGutter, dRow));
        line.PaintText(dGutter + TEXT_MARGIN - m_nScrollX, dTop, nSide, nLine, row, true, CTextRange());
        painter.restore();
    }
}
