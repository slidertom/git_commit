#ifndef __DIFF_WINDOW_H__
#define __DIFF_WINDOW_H__
#pragma once

#include <functional>

#include <QMainWindow>
#include <QSet>

#include "DiffDocument.h"

class CDiffView;
class CLineDiffBar;
class CLocatorBar;
class QAction;
class QCheckBox;
class QDialog;
class QGridLayout;
class QLabel;
class QLineEdit;
class QMenu;
class QScrollBar;

// The diff window: two versions of a file side by side, with the functions, keys and colours of TortoiseGitMerge,
// the syntax colours of KSyntaxHighlighting and the map preview of Kommit.
class CDiffWindow final : public QMainWindow
{
    Q_OBJECT

// Construction
public:
    // sLeft, sRight: "<revision>:<path>" or the path of a working tree file.
    CDiffWindow(const QString &sTop, const QString &sLeft, const QString &sRight);

// Operations
public:
    // Reads the two files and compares them. A binary file gives a message and false.
    bool Load();
    // TortoiseGitMerge shows the first difference after the start.
    void GoToFirstDifference();

// Implementation
protected:
    void closeEvent(QCloseEvent *pEvent) override;
    bool eventFilter(QObject *pObject, QEvent *pEvent) override;

private:
    QAction &AddAction(QMenu &menu, const QString &sText, const QString &sIcon, const QList<QKeySequence> &keys, const std::function<void()> &function);
    // A check action that keeps its state in the settings under sKey. The function gets the new state.
    QAction &AddCheckAction(QMenu &menu, const QString &sText, const QString &sKey, bool bDefault, const QList<QKeySequence> &keys, const std::function<void(bool)> &function);
    void CreateMenus();
    void CreateFindDialog();
    void Compare();
    void BuildRows();
    void UpdateLayout();
    // Shows the header titles, shortened to the width of the labels.
    void ElideHeaders();
    void UpdateScrollBars();
    void SetTopRow(int nRow);
    void ShowRow(int nRow);
    // The first line of file nSide in view row nRow or after it; the number of lines when no row after it has a line.
    int LineAt(int nRow, int nSide) const;
    // The first view row with line nLine of file nSide or a later line; the last row when no row has such a line.
    int RowOfLine(int nSide, int nLine) const;
    // Runs a change of the rows, and keeps the top row and the caret on their lines of the left file. nNewSide: the file of
    // these lines after the change; 1 after the switch of left and right.
    void KeepPlace(const std::function<void()> &change, int nNewSide = 0);
    // The view row of the line of file nSide in model row nModelRow; a collapsed run of equal lines is expanded first.
    int ShowModelRow(int nModelRow, int nSide);
    int ActiveSide() const;
    void SetCaret(CTextPos pos, bool bExtend);
    void Select(int nRow, const CTextRange &range);
    void RepaintViews();
    void GoToDifference(int nFromRow, bool bNext);
    void GoToInlineDifference(bool bNext);
    void Find(bool bNext);
    qsizetype FindIn(const QString &sText, qsizetype nFrom, bool bForward) const;
    void GoToLine();
    QString SelectedText() const;
    void OnDoubleClick(int nIndex, CTextPos pos);
    void ShowPreview(int nRow, int nY);
    bool OnViewKey(const QKeyEvent &event);

// Attributes
private:
    const QString m_sTop;
    QString m_specs[2];
    CDiffDocument m_doc;
    CDiffOptions m_options;
    QSet<int> m_expanded;  // runs of equal lines that a double-click on their marker expanded
    int m_nMaxColumns {0};

    QGridLayout *m_pGrid;
    QLabel *m_pHeaders[2];
    CDiffView *m_pViews[2];
    CLocatorBar *m_pLocator;
    CLineDiffBar *m_pLineBar;
    QScrollBar *m_pVBar;
    QScrollBar *m_pHBar;
    QWidget *m_pPreview;
    CDiffView *m_pPreviewViews[2];
    QLabel *m_pStatus[2];

    QDialog *m_pFindDialog;
    QLineEdit *m_pFindText;
    QCheckBox *m_pMatchCase;
    QCheckBox *m_pWholeWord;

    QAction *m_pOnePane;
    QAction *m_pCollapse;
    QAction *m_pLineDiffBar;
};

#endif
