#ifndef __BLAME_VIEW_H__
#define __BLAME_VIEW_H__
#pragma once

#include <QColor>
#include <QPlainTextEdit>
#include <QSet>

#include "BlameData.h"

// The columns of the blame area that the View menu of TortoiseGitBlame turns on and off. The hash column is always there.
class CBlameColumns final
{
// Attributes
public:
    bool m_bLogId {false};    // "Show log ID instead of SHA-1"
    bool m_bAuthor {true};
    bool m_bDate {false};
    bool m_bPath {false};
    bool m_bOrigLine {false};
};

// The text of the blamed file with the blame area at its left, as the view of TortoiseGitBlame: the locator bar, the blame
// columns and the line numbers. The line colours show the age of each line and the lines of the selected commits.
class CBlameView final : public QPlainTextEdit
{
    Q_OBJECT

    friend class CBlameMargin;

// Construction
public:
    explicit CBlameView(QWidget &parent);

// Operations
public:
    // lines: the text of the file, one item for each line of the blame data. nLogCount: the number of revisions of the log pane.
    void SetBlame(const QStringList &lines, const CBlameData &data, int nLogCount);
    const CBlameData &Data() const;
    void SetColumns(const CBlameColumns &columns);
    void SetColorByAge(bool bColorByAge);
    // The indexes of the selected commits in CBlameData::m_commits.
    void SetSelected(const QSet<int> &commits);
    const QSet<int> &Selected() const;
    // The line that the find dialog found: a frame around its blame columns; -1 for none.
    void SetFoundLine(int nLine);
    int FirstVisibleLine() const;
    // Shows line nLine (from 0) at the top of the window.
    void ScrollToLine(int nLine);
    // Puts the caret on line nLine, selects the line for bSelect, and shows it a third from the top when it is not visible.
    void GoToLine(int nLine, bool bSelect);

signals:
    void lineClicked(int nLine, bool bControl);
    void lineHovered(int nLine, const QPoint &globalPos);
    void lineMenu(int nLine, const QPoint &globalPos);

// Implementation
protected:
    void resizeEvent(QResizeEvent *pEvent) override;
    void paintEvent(QPaintEvent *pEvent) override;
    void changeEvent(QEvent *pEvent) override;

private:
    void UpdateColors();
    void UpdateMarginWidth();
    // The background of a line in the text and in the locator bar; not valid for the window colour.
    QColor LineColor(int nLine) const;
    int LineAt(int nY) const;
    void PaintMargin(QPaintEvent &event);
    void SetHoverLine(int nLine);

// Attributes
private:
    QWidget *m_pMargin;
    CBlameData m_data;
    int m_nLogCount {0};
    CBlameColumns m_columns;
    bool m_bColorByAge {true};
    QSet<int> m_selected;
    int m_nHoverLine {-1};
    int m_nFoundLine {-1};

    // Widths of the parts of the blame area; 0 for a column that is off.
    int m_nHashWidth {0};
    int m_nAuthorWidth {0};
    int m_nDateWidth {0};
    int m_nPathWidth {0};
    int m_nOrigLineWidth {0};
    int m_nNumberWidth {0};

    // The colours of TortoiseGitBlame for a light or a dark window.
    QColor m_newColor;
    QColor m_oldColor;
    QColor m_selectedColor;
    QColor m_selectedText;
    QColor m_hoverColor;
    QColor m_numberText;
    QColor m_numberBack;
};

#endif
