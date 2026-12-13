#ifndef __DIFF_DOCUMENT_H__
#define __DIFF_DOCUMENT_H__
#pragma once

#include <utility>

#include <QFont>
#include <QList>
#include <QString>

#include "DiffColors.h"
#include "DiffFile.h"
#include "DiffModel.h"
#include "SyntaxFormats.h"

class QPalette;

// One row of the diff views: a row of the diff model, or a marker of collapsed equal lines.
class CViewRow final
{
// Attributes
public:
    int m_nRow {0};     // index in CDiffModel::m_rows; for a marker the first collapsed row
    int m_nSide {-1};   // one-pane view: the file of the shown line; -1 in the two-pane view, where each view shows its own file
    int m_nHidden {0};  // marker: the number of collapsed rows; 0 for a row with a line
    int m_nRun {0};     // marker: the first row of its run of equal lines, the key to expand it
};

// A place in the text of a view: a view row and a character of its line.
class CTextPos final
{
// Attributes
public:
    int m_nRow {0};
    int m_nChar {0};
};

// The data that the views, the locator bar and the line diff bar of the diff window show.
class CDiffDocument final
{
// Construction
public:
    explicit CDiffDocument(const QPalette &palette);

// Attributes
public:
    CDiffFile m_files[2];
    QList<QList<CFormatRun>> m_syntax[2];
    CDiffModel m_model;
    QList<CViewRow> m_rows;
    CDiffColors m_colors;
    QFont m_font;
    bool m_bShowWhitespace {true};
    bool m_bSyntax {true};
    bool m_bInline {true};
    QString m_sMarkWord;      // the word of the last double-click: TortoiseGitMerge marks all its places
    int m_nActiveView {0};    // the view with the caret and the selection
    CTextPos m_anchor;        // the selection is from m_anchor to m_caret
    CTextPos m_caret;

// Operations
public:
    double RowHeight() const;
    double CharWidth() const;
    // Width of the line number column with the line mark: as for the largest line number of the two files.
    double GutterWidth() const;
    // The file that a view row shows in the view of nViewSide (0, 1, or -1 for the one-pane view).
    int Side(const CViewRow &row, int nViewSide) const;
    // The line that a view row shows in the view of nViewSide: -1 for a marker and for a filler line.
    int Line(const CViewRow &row, int nViewSide) const;
    // The text of that line; empty for a marker and for a filler line.
    QString Text(const CViewRow &row, int nViewSide) const;
    // The start and the end of the selection in the order of the text.
    std::pair<CTextPos, CTextPos> Selection() const;
    // The places of the marked word in sText, as whole words.
    QList<CTextRange> MarkRanges(const QString &sText) const;
};

#endif
