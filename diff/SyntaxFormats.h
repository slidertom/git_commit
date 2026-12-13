#ifndef __SYNTAX_FORMATS_H__
#define __SYNTAX_FORMATS_H__
#pragma once

#include <QColor>
#include <QList>
#include <QString>
#include <QStringList>

// Text format of a part of a line from the syntax definition of the file.
class CFormatRun final
{
// Attributes
public:
    int m_nStart {0};
    int m_nLength {0};
    QColor m_color;  // not valid for the normal text colour
    bool m_bBold {false};
    bool m_bItalic {false};
};

namespace syntax_formats
{
    // The format runs of each line, with the KSyntaxHighlighting definition for the file name of sPath and its theme for a dark
    // or a light window. A file type without a definition gives lines without runs.
    QList<QList<CFormatRun>> Lines(const QStringList &lines, const QString &sPath, bool bDark);
}

#endif
