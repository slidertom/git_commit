#ifndef __DIFF_FILE_H__
#define __DIFF_FILE_H__
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// Line end of one line of a file.
enum class EEol
{
    None,  // the last line of a file without a line end
    LF,
    CRLF
};

// One side of the diff window: a file of a revision or of the working tree.
class CDiffFile final
{
// Attributes
public:
    QString m_sSpec;      // the argument of the command line: "<revision>:<path>" or the absolute path of a working tree file
    QString m_sPath;      // path from the root folder of the repository
    QString m_sTitle;     // "<path>: <revision>" or "<path>: Working Tree", as the pane header of TortoiseGitMerge
    QStringList m_lines;  // the lines without their line ends
    QList<EEol> m_eols;   // the line end of each line
    QString m_sEncoding;  // ASCII, UTF-8, UTF-8 BOM, UTF-16LE BOM, UTF-16BE BOM or ANSI
    bool m_bBinary {false};
};

namespace diff_file
{
    // Reads sSpec: "<revision>:<path>" of the repository with the root folder sTop, or the absolute path of a working tree file.
    // A revision without the path (an added file, a deleted file, the parent of a root commit) and a deleted working tree file
    // give an empty file.
    CDiffFile Load(const QString &sTop, const QString &sSpec);

    // The line end of the file for the status bar: CRLF, LF, or CRLF/LF for a file with both.
    QString EolText(const CDiffFile &file);
}

#endif
