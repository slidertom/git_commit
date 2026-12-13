#include "DiffModel.h"

#include <algorithm>
#include <vector>

#include <QFile>
#include <QRegularExpression>
#include <QTemporaryDir>

#include "DiffFile.h"
#include "git_util.h"

// The LCS table of the inline diff of a line pair has at most this number of cells. A longer pair gets no inline diff,
// as a line over the "max line length for inline diffs" of TortoiseGitMerge.
static constexpr qint64 MAX_INLINE_CELLS = 1000000;

// Equal characters between two changes of a line that are shorter than this are shown as a part of the change:
// single equal letters in a changed word only make the marks hard to read.
static constexpr int MIN_EQUAL_CHARS = 3;

// One change block of "git diff -U0": m_nCount lines from line m_nStart (from 0) of each file.
class CHunk final
{
// Attributes
public:
    int m_nStart[2] {0, 0};
    int m_nCount[2] {0, 0};
};

// The text of a line that git compares: without what the compare options ignore.
static QString CompareText(const CDiffFile &file, qsizetype nLine, const CDiffOptions &options)
{
    QString sText = options.m_bIgnoreCase ? file.m_lines[nLine].toLower() : file.m_lines[nLine];
    if ( !options.m_bIgnoreEol && file.m_eols[nLine] == EEol::CRLF )
    {
        sText += QLatin1Char('\r');
    }
    return sText;
}

static void WriteCompareFile(const QString &sPath, const CDiffFile &file, const CDiffOptions &options)
{
    QByteArray data;
    for (qsizetype i = 0; i < file.m_lines.size(); ++i)
    {
        data += CompareText(file, i, options).toUtf8() + '\n';
    }
    QFile output(sPath);
    output.open(QIODevice::WriteOnly);
    output.write(data);
}

static QList<CHunk> ParseHunks(const QByteArray &output)
{
    static const QRegularExpression header(QStringLiteral(R"(^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@)"));
    QList<CHunk> hunks;
    for (const QByteArray &line : output.split('\n'))
    {
        if ( !line.startsWith("@@ ") )
        {
            continue;
        }
        const QRegularExpressionMatch match = header.match(QString::fromLatin1(line));
        CHunk hunk;
        for (int nSide = 0; nSide < 2; ++nSide)
        {
            const int nFirst = match.captured(1 + 2 * nSide).toInt();
            // Without a count the hunk has one line. With the count 0, the first number is the line before the change.
            const int nCount = match.hasCaptured(2 + 2 * nSide) ? match.captured(2 + 2 * nSide).toInt() : 1;
            hunk.m_nStart[nSide] = nCount == 0 ? nFirst : nFirst - 1;
            hunk.m_nCount[nSide] = nCount;
        }
        hunks << hunk;
    }
    return hunks;
}

bool diff_text::IsWordChar(QChar c)
{
    return c.isLetterOrNumber() || c == QLatin1Char('_');
}

bool diff_text::IsWholeWord(const QString &sText, qsizetype nPos, qsizetype nLength)
{
    const qsizetype nEnd = nPos + nLength;
    return (nPos == 0 || !IsWordChar(sText[nPos - 1])) && (nEnd == sText.size() || !IsWordChar(sText[nEnd]));
}

static bool IsSpace(QChar c)
{
    return c == QLatin1Char(' ') || c == QLatin1Char('\t');
}

// The tokens of the inline diff: each character, or in the word mode of TortoiseGitMerge a run of letters and digits,
// a run of white space, and each other character.
static QList<CTextRange> Tokens(const QString &sText, bool bWordWise)
{
    QList<CTextRange> tokens;
    qsizetype i = 0;
    while ( i < sText.size() )
    {
        qsizetype nEnd = i + 1;
        if ( bWordWise && (diff_text::IsWordChar(sText[i]) || IsSpace(sText[i])) )
        {
            const bool bWord = diff_text::IsWordChar(sText[i]);
            while ( nEnd < sText.size() && (bWord ? diff_text::IsWordChar(sText[nEnd]) : IsSpace(sText[nEnd])) )
            {
                ++nEnd;
            }
        }
        tokens << CTextRange{int(i), int(nEnd - i)};
        i = nEnd;
    }
    return tokens;
}

static bool IsBlank(QStringView text)
{
    return std::all_of(text.begin(), text.end(), IsSpace);
}

static bool SameToken(QStringView a, QStringView b, const CDiffOptions &options)
{
    // The white space options also apply to the inline diff: white space is equal to other white space.
    if ( options.m_nWhitespace != EWhitespace::Compare && IsBlank(a) && IsBlank(b) )
    {
        return true;
    }
    return a.compare(b, options.m_bIgnoreCase ? Qt::CaseInsensitive : Qt::CaseSensitive) == 0;
}

// The inline diff of a pair of changed lines: the longest common token sequence, and the other tokens as changed ranges.
static void SetInline(CDiffRow &row, const QString &sLeft, const QString &sRight, const CDiffOptions &options)
{
    const QStringView texts[2] = {sLeft, sRight};
    const QList<CTextRange> tokens[2] = {Tokens(sLeft, options.m_bWordWise), Tokens(sRight, options.m_bWordWise)};
    auto token = [&](int nSide, qsizetype i) { return texts[nSide].mid(tokens[nSide][i].m_nStart, tokens[nSide][i].m_nLength); };
    auto same = [&](qsizetype i, qsizetype j) { return SameToken(token(0, i), token(1, j), options); };
    const qsizetype n = tokens[0].size();
    const qsizetype m = tokens[1].size();

    qsizetype nPrefix = 0;
    while ( nPrefix < n && nPrefix < m && same(nPrefix, nPrefix) )
    {
        ++nPrefix;
    }
    qsizetype nSuffix = 0;
    while ( nSuffix < n - nPrefix && nSuffix < m - nPrefix && same(n - 1 - nSuffix, m - 1 - nSuffix) )
    {
        ++nSuffix;
    }
    const qsizetype nRows = n - nPrefix - nSuffix;
    const qsizetype nCols = m - nPrefix - nSuffix;
    if ( qint64(nRows) * nCols > MAX_INLINE_CELLS )
    {
        return;
    }

    // lcs[i][j]: length of the longest common sequence of the middle tokens from i and from j.
    std::vector<int> lcs((nRows + 1) * (nCols + 1), 0);
    auto at = [&](qsizetype i, qsizetype j) -> int & { return lcs[i * (nCols + 1) + j]; };
    for (qsizetype i = nRows - 1; i >= 0; --i)
    {
        for (qsizetype j = nCols - 1; j >= 0; --j)
        {
            at(i, j) = same(nPrefix + i, nPrefix + j) ? at(i + 1, j + 1) + 1 : std::max(at(i + 1, j), at(i, j + 1));
        }
    }

    QList<bool> equal[2] = {QList<bool>(n, false), QList<bool>(m, false)};
    for (qsizetype k = 0; k < nPrefix; ++k)
    {
        equal[0][k] = equal[1][k] = true;
    }
    for (qsizetype k = 0; k < nSuffix; ++k)
    {
        equal[0][n - 1 - k] = equal[1][m - 1 - k] = true;
    }
    // The common sequence of the middle as runs of token pairs that follow each other on both sides.
    QList<QList<std::pair<qsizetype, qsizetype>>> runs;
    qsizetype i = 0;
    qsizetype j = 0;
    while ( i < nRows && j < nCols )
    {
        if ( same(nPrefix + i, nPrefix + j) )
        {
            if ( runs.isEmpty() || runs.last().last() != std::pair(nPrefix + i - 1, nPrefix + j - 1) )
            {
                runs.append(QList<std::pair<qsizetype, qsizetype>>());
            }
            runs.last().append(std::pair(nPrefix + i, nPrefix + j));
            ++i;
            ++j;
        }
        else if ( at(i + 1, j) >= at(i, j + 1) )
        {
            ++i;
        }
        else
        {
            ++j;
        }
    }
    for (const QList<std::pair<qsizetype, qsizetype>> &run : runs)
    {
        int nChars = 0;
        for (const auto &[nLeft, nRight] : run)
        {
            nChars += tokens[0][nLeft].m_nLength;
        }
        if ( nChars < MIN_EQUAL_CHARS )
        {
            continue;
        }
        for (const auto &[nLeft, nRight] : run)
        {
            equal[0][nLeft] = equal[1][nRight] = true;
        }
    }

    int nEqual = 0;
    int nChanged = 0;
    QList<CTextRange> changed[2];
    for (int nSide = 0; nSide < 2; ++nSide)
    {
        for (qsizetype k = 0; k < tokens[nSide].size(); ++k)
        {
            const CTextRange &range = tokens[nSide][k];
            if ( equal[nSide][k] )
            {
                nEqual += range.m_nLength;
                continue;
            }
            nChanged += range.m_nLength;
            if ( !changed[nSide].isEmpty() && changed[nSide].last().m_nStart + changed[nSide].last().m_nLength == range.m_nStart )
            {
                changed[nSide].last().m_nLength += range.m_nLength;
            }
            else
            {
                changed[nSide] << range;
            }
        }
    }
    // As in TortoiseGitMerge, two very different lines get no inline diff: the marks would cover the full lines.
    if ( nEqual < nChanged )
    {
        return;
    }
    row.m_bInline = true;
    row.m_inline[0] = changed[0];
    row.m_inline[1] = changed[1];
}

CDiffModel diff_model::Compare(const CDiffFile &left, const CDiffFile &right, const CDiffOptions &options)
{
    CDiffModel model;
    QTemporaryDir dir;
    WriteCompareFile(dir.filePath(QStringLiteral("left")), left, options);
    WriteCompareFile(dir.filePath(QStringLiteral("right")), right, options);
    QStringList args{"diff", "--no-index", "--no-color", "--no-ext-diff", "-U0"};
    if ( options.m_nWhitespace == EWhitespace::IgnoreChanges )
    {
        args << QStringLiteral("--ignore-space-change");
    }
    else if ( options.m_nWhitespace == EWhitespace::IgnoreAll )
    {
        args << QStringLiteral("--ignore-all-space");
    }
    args << QStringLiteral("--") << QStringLiteral("left") << QStringLiteral("right");
    const CGitOutput diff = git_util::Run(dir.path(), args);
    // git diff ends with the exit code 1 also when the files differ; then it gives the diff.
    if ( !diff.m_bOk && diff.m_output.isEmpty() )
    {
        model.m_sError = diff.m_sError;
        return model;
    }

    int nLine[2] = {0, 0};
    auto addEqual = [&](int nLeftEnd)
    {
        for (; nLine[0] < nLeftEnd; ++nLine[0], ++nLine[1])
        {
            CDiffRow row;
            row.m_nLine[0] = nLine[0];
            row.m_nLine[1] = nLine[1];
            if ( left.m_lines[nLine[0]] != right.m_lines[nLine[1]] )
            {
                row.m_nState[0] = row.m_nState[1] = EDiffState::Ignored;
            }
            model.m_rows << row;
        }
    };
    int nBlock = 0;
    for (const CHunk &hunk : ParseHunks(diff.m_output))
    {
        addEqual(hunk.m_nStart[0]);
        const int nCount = std::max(hunk.m_nCount[0], hunk.m_nCount[1]);
        // Only a block with the same number of lines on both sides has modified lines. In other blocks the two lines of a row
        // have no relation, and TortoiseGitMerge shows no inline diff for them.
        const bool bModified = hunk.m_nCount[0] == hunk.m_nCount[1];
        for (int k = 0; k < nCount; ++k)
        {
            CDiffRow row;
            row.m_nBlock = nBlock;
            for (int nSide = 0; nSide < 2; ++nSide)
            {
                const bool bLine = k < hunk.m_nCount[nSide];
                row.m_nLine[nSide] = bLine ? hunk.m_nStart[nSide] + k : -1;
                row.m_nState[nSide] = !bLine ? EDiffState::Empty : nSide == 0 ? EDiffState::Removed : EDiffState::Added;
            }
            if ( bModified )
            {
                SetInline(row, left.m_lines[row.m_nLine[0]], right.m_lines[row.m_nLine[1]], options);
            }
            model.m_rows << row;
        }
        model.m_nRemoved += hunk.m_nCount[0];
        model.m_nAdded += hunk.m_nCount[1];
        nLine[0] = hunk.m_nStart[0] + hunk.m_nCount[0];
        nLine[1] = hunk.m_nStart[1] + hunk.m_nCount[1];
        ++nBlock;
    }
    addEqual(int(left.m_lines.size()));
    return model;
}
