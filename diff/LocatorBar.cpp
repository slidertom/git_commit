#include "LocatorBar.h"

#include <QMouseEvent>
#include <QPainter>

#include "DiffDocument.h"

CLocatorBar::CLocatorBar(const CDiffDocument &doc, QWidget &parent)
    : QWidget(&parent)
    , m_doc(doc)
{
    setFixedWidth(28);
    setMouseTracking(true);
}

void CLocatorBar::SetColumns(int nColumns)
{
    m_nColumns = nColumns;
    update();
}

void CLocatorBar::SetVisibleRows(int nTop, int nCount)
{
    m_nTop = nTop;
    m_nVisible = nCount;
    update();
}

int CLocatorBar::RowAt(double dY) const
{
    return std::clamp(int(dY * m_doc.m_rows.size() / std::max(1, height())), 0, std::max(0, int(m_doc.m_rows.size()) - 1));
}

void CLocatorBar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), m_doc.m_colors.m_normal);
    const qsizetype nRows = m_doc.m_rows.size();
    // Two empty files: an added empty file has no rows.
    if ( nRows == 0 )
    {
        return;
    }
    const double dScale = double(height()) / nRows;
    const double dColumn = double(width()) / m_nColumns;
    for (qsizetype i = 0; i < nRows; ++i)
    {
        const CViewRow &viewRow = m_doc.m_rows[i];
        if ( viewRow.m_nHidden > 0 )
        {
            continue;
        }
        for (int nColumn = 0; nColumn < m_nColumns; ++nColumn)
        {
            const EDiffState nState = m_doc.m_model.m_rows[viewRow.m_nRow].m_nState[m_doc.Side(viewRow, nColumn)];
            if ( nState == EDiffState::Normal || nState == EDiffState::Ignored )
            {
                continue;
            }
            painter.fillRect(QRectF(nColumn * dColumn, i * dScale, dColumn, std::max(1.0, dScale)), m_doc.m_colors.Background(nState));
        }
    }
    painter.setPen(m_doc.m_colors.m_text);
    painter.drawRect(QRectF(0.5, m_nTop * dScale + 0.5, width() - 1.0, std::max(2.0, m_nVisible * dScale - 1.0)));
}

void CLocatorBar::mousePressEvent(QMouseEvent *pEvent)
{
    if ( pEvent->button() == Qt::LeftButton )
    {
        emit scrollWanted(RowAt(pEvent->position().y()));
    }
}

void CLocatorBar::mouseMoveEvent(QMouseEvent *pEvent)
{
    const int nRow = RowAt(pEvent->position().y());
    if ( (pEvent->buttons() & Qt::LeftButton) != 0 )
    {
        emit scrollWanted(nRow);
    }
    emit hovered(nRow, int(pEvent->position().y()));
}

void CLocatorBar::leaveEvent(QEvent *)
{
    emit left();
}
