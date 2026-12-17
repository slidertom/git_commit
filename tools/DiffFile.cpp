#include "DiffFile.h"

#include <algorithm>

#include <QDir>
#include <QFile>
#include <QStringDecoder>

#include "git_util.h"

// Splits sText into lines and line ends.
static void SetText(CDiffFile &file, const QString &sText)
{
    const QStringList parts = sText.split(QLatin1Char('\n'));
    for (qsizetype i = 0; i < parts.size(); ++i)
    {
        QString sLine = parts[i];
        const bool bLast = i == parts.size() - 1;
        // A file that ends with a line end gives an empty last part: it is not a line.
        if ( bLast && sLine.isEmpty() )
        {
            break;
        }
        EEol nEol = bLast ? EEol::None : EEol::LF;
        if ( !bLast && sLine.endsWith(QLatin1Char('\r')) )
        {
            sLine.chop(1);
            nEol = EEol::CRLF;
        }
        file.m_lines << sLine;
        file.m_eols << nEol;
    }
}

// Finds the encoding of data as TortoiseGitMerge does: from the byte order mark, else ASCII, UTF-8 or the 8-bit ANSI code page.
static void SetData(CDiffFile &file, const QByteArray &data)
{
    if ( data.startsWith("\xEF\xBB\xBF") )
    {
        file.m_sEncoding = QStringLiteral("UTF-8 BOM");
        SetText(file, QString::fromUtf8(data.mid(3)));
        return;
    }
    if ( data.startsWith("\xFF\xFE") || data.startsWith("\xFE\xFF") )
    {
        const bool bLittleEndian = data.startsWith("\xFF\xFE");
        file.m_sEncoding = bLittleEndian ? QStringLiteral("UTF-16LE BOM") : QStringLiteral("UTF-16BE BOM");
        QStringDecoder decoder(bLittleEndian ? QStringDecoder::Utf16LE : QStringDecoder::Utf16BE);
        SetText(file, decoder.decode(data.mid(2)));
        return;
    }
    // Without the byte order mark of UTF-16, a zero byte shows a binary file.
    if ( data.contains('\0') )
    {
        file.m_bBinary = true;
        return;
    }
    if ( std::all_of(data.cbegin(), data.cend(), [](char c) { return static_cast<unsigned char>(c) < 0x80; }) )
    {
        file.m_sEncoding = QStringLiteral("ASCII");
        SetText(file, QString::fromLatin1(data));
        return;
    }
    QStringDecoder utf8(QStringDecoder::Utf8);
    const QString sText = utf8.decode(data);
    if ( !utf8.hasError() )
    {
        file.m_sEncoding = QStringLiteral("UTF-8");
        SetText(file, sText);
        return;
    }
    // Linux has no ANSI code page: Latin-1 shows each byte as one character.
    file.m_sEncoding = QStringLiteral("ANSI");
    SetText(file, QString::fromLatin1(data));
}

CDiffFile diff_file::Load(const QString &sTop, const QString &sSpec)
{
    CDiffFile file;
    file.m_sSpec = sSpec;
    // A deleted working tree file gives an empty file: QFile reads nothing.
    if ( QDir::isAbsolutePath(sSpec) )
    {
        file.m_sPath = QDir(sTop).relativeFilePath(sSpec);
        file.m_sTitle = file.m_sPath + QStringLiteral(": Working Tree");
        QFile input(sSpec);
        input.open(QIODevice::ReadOnly);
        SetData(file, input.readAll());
        return file;
    }
    const qsizetype nColon = sSpec.indexOf(QLatin1Char(':'));
    const QString sRevision = sSpec.left(nColon);
    file.m_sPath = sSpec.mid(nColon + 1);
    const QString sShort = git_util::Text(sTop, {"rev-parse", "--short=8", "--verify", "--quiet", sRevision + QStringLiteral("^{commit}")});
    file.m_sTitle = file.m_sPath + QStringLiteral(": ") + (sShort.isEmpty() ? sRevision : sShort);
    // git cat-file gives no output for a revision without the path.
    SetData(file, git_util::Run(sTop, {"cat-file", "blob", sSpec}).m_output);
    return file;
}

QString diff_file::EolText(const CDiffFile &file)
{
    const bool bCrLf = file.m_eols.contains(EEol::CRLF);
    const bool bLf = file.m_eols.contains(EEol::LF);
    if ( bCrLf && bLf )
    {
        return QStringLiteral("CRLF/LF");
    }
    if ( bCrLf )
    {
        return QStringLiteral("CRLF");
    }
    return bLf ? QStringLiteral("LF") : QString();
}
