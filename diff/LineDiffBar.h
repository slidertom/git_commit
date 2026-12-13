#ifndef __LINE_DIFF_BAR_H__
#define __LINE_DIFF_BAR_H__
#pragma once

#include <QWidget>

class CDiffDocument;

// The line diff bar of TortoiseGitMerge: the line of the left file above the line of the right file, for the row of the caret
// or of the mouse.
class CLineDiffBar final : public QWidget
{
// Construction
public:
    CLineDiffBar(const CDiffDocument &doc, QWidget &parent);

// Operations
public:
    void SetRow(int nViewRow);
    void SetScrollX(int nX);

// Implementation
protected:
    void paintEvent(QPaintEvent *pEvent) override;

// Attributes
private:
    const CDiffDocument &m_doc;
    int m_nRow {0};
    int m_nScrollX {0};
};

#endif
