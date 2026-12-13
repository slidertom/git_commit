#ifndef __DIFF_MODEL_H__
#define __DIFF_MODEL_H__
#pragma once

#include <QList>
#include <QString>

class CDiffFile;

// State of one side of a row: the line states of TortoiseGitMerge.
enum class EDiffState
{
    Normal,   // an equal line
    Ignored,  // an equal line with a difference that the compare options ignore: white space, line end or case
    Removed,
    Added,
    Empty     // a filler line: only the other file has a line here
};

// The white space options of TortoiseGitMerge.
enum class EWhitespace
{
    Compare,
    IgnoreChanges,
    IgnoreAll
};

// How the diff compares the lines.
class CDiffOptions final
{
// Attributes
public:
    EWhitespace m_nWhitespace {EWhitespace::Compare};
    bool m_bIgnoreEol {true};    // TortoiseGitMerge ignores the line ends by default
    bool m_bIgnoreCase {false};
    bool m_bWordWise {false};    // inline diff of words instead of characters
};

// Characters [m_nStart, m_nStart + m_nLength) of a line.
class CTextRange final
{
// Attributes
public:
    int m_nStart {0};
    int m_nLength {0};
};

// One row of the two-pane view: a line of each file, or a filler line on the side without a line.
class CDiffRow final
{
// Attributes
public:
    int m_nLine[2] {-1, -1};  // line of each file; -1 for a filler line
    EDiffState m_nState[2] {EDiffState::Normal, EDiffState::Normal};
    int m_nBlock {-1};        // number of the change block; -1 for an equal line
    bool m_bInline {false};   // a pair of changed lines that is similar enough for the inline diff
    QList<CTextRange> m_inline[2];  // the changed characters of each line of an inline diff
};

// The result of the compare of two files.
class CDiffModel final
{
// Attributes
public:
    QList<CDiffRow> m_rows;
    int m_nRemoved {0};
    int m_nAdded {0};
    QString m_sError;  // the error of git; the rows are then empty
};

namespace diff_text
{
    // A letter, a digit or "_": a character of a word for the word-wise inline diff, the double-click and the find.
    bool IsWordChar(QChar c);
    // The text [nPos, nPos + nLength) of sText is a whole word: no word character is next to it.
    bool IsWholeWord(const QString &sText, qsizetype nPos, qsizetype nLength);
}

namespace diff_model
{
    // Compares the two files with "git diff -U0" and makes the rows of the two-pane view with the inline diff of the changed line pairs.
    CDiffModel Compare(const CDiffFile &left, const CDiffFile &right, const CDiffOptions &options);
}

#endif
