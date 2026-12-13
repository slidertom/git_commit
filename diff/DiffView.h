#ifndef __DIFF_VIEW_H__
#define __DIFF_VIEW_H__
#pragma once

#include <QWidget>

#include "DiffDocument.h"

// One pane of the diff window. The window sets the side, the first row and the horizontal scroll; the view sends the mouse
// actions as places in its rows.
class CDiffView final : public QWidget
{
    Q_OBJECT

// Construction
public:
    // nIndex: the number of the view for the selection (0 or 1); -1 for a view of the map preview, which has no selection.
    CDiffView(const CDiffDocument &doc, int nIndex, QWidget &parent);

// Operations
public:
    // nSide: 0 for the left file, 1 for the right file, -1 for the one-pane view, which shows the file of each row.
    void SetSide(int nSide);
    void SetTopRow(int nRow);
    void SetScrollX(int nX);
    int VisibleRows() const;
    // Width of the text part, without the line numbers.
    int TextWidth() const;

signals:
    void pressed(int nIndex, CTextPos pos, bool bShift);
    void dragged(int nIndex, CTextPos pos);
    void doubleClicked(int nIndex, CTextPos pos);
    void hovered(int nRow);
    void contextMenuWanted(QPoint globalPos);

// Implementation
protected:
    void paintEvent(QPaintEvent *pEvent) override;
    void mousePressEvent(QMouseEvent *pEvent) override;
    void mouseMoveEvent(QMouseEvent *pEvent) override;
    void mouseDoubleClickEvent(QMouseEvent *pEvent) override;
    void contextMenuEvent(QContextMenuEvent *pEvent) override;

private:
    CTextPos PosAt(const QPointF &point) const;

// Attributes
private:
    const CDiffDocument &m_doc;
    const int m_nIndex;
    int m_nSide {0};
    int m_nTopRow {0};
    int m_nScrollX {0};
};

#endif
