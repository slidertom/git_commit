#ifndef __LOCATOR_BAR_H__
#define __LOCATOR_BAR_H__
#pragma once

#include <QWidget>

class CDiffDocument;

// The locator bar of TortoiseGitMerge: the changes of the whole file in one column for each pane, and a frame for the visible rows.
// A click or a drag scrolls the views; the mouse over the bar asks for the map preview (as Kommit shows it).
class CLocatorBar final : public QWidget
{
    Q_OBJECT

// Construction
public:
    CLocatorBar(const CDiffDocument &doc, QWidget &parent);

// Operations
public:
    // 2 for the two-pane view, 1 for the one-pane view.
    void SetColumns(int nColumns);
    void SetVisibleRows(int nTop, int nCount);

signals:
    void scrollWanted(int nRow);
    void hovered(int nRow, int nY);
    void left();

// Implementation
protected:
    void paintEvent(QPaintEvent *pEvent) override;
    void mousePressEvent(QMouseEvent *pEvent) override;
    void mouseMoveEvent(QMouseEvent *pEvent) override;
    void leaveEvent(QEvent *pEvent) override;

private:
    int RowAt(double dY) const;

// Attributes
private:
    const CDiffDocument &m_doc;
    int m_nColumns {2};
    int m_nTop {0};
    int m_nVisible {0};
};

#endif
