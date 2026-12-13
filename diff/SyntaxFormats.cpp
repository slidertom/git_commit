#include "SyntaxFormats.h"

#include <KSyntaxHighlighting/AbstractHighlighter>
#include <KSyntaxHighlighting/Definition>
#include <KSyntaxHighlighting/Format>
#include <KSyntaxHighlighting/Repository>
#include <KSyntaxHighlighting/State>
#include <KSyntaxHighlighting/Theme>

namespace
{
// Collects the formats of KSyntaxHighlighting line by line, without a text document.
class CRunCollector final : public KSyntaxHighlighting::AbstractHighlighter
{
// Operations
public:
    QList<QList<CFormatRun>> Lines(const QStringList &lines)
    {
        QList<QList<CFormatRun>> result;
        result.reserve(lines.size());
        KSyntaxHighlighting::State state;
        for (const QString &sLine : lines)
        {
            m_runs.clear();
            state = highlightLine(sLine, state);
            result << m_runs;
        }
        return result;
    }

// Implementation
protected:
    void applyFormat(int nOffset, int nLength, const KSyntaxHighlighting::Format &format) override
    {
        if ( format.isDefaultTextStyle(theme()) )
        {
            return;
        }
        m_runs << CFormatRun{nOffset, nLength, format.hasTextColor(theme()) ? format.textColor(theme()) : QColor(), format.isBold(theme()), format.isItalic(theme())};
    }

// Attributes
private:
    QList<CFormatRun> m_runs;
};
}

// The definitions of KSyntaxHighlighting: their files are read once, and a definition needs its repository.
static KSyntaxHighlighting::Repository &Repository()
{
    static KSyntaxHighlighting::Repository repository;
    return repository;
}

QList<QList<CFormatRun>> syntax_formats::Lines(const QStringList &lines, const QString &sPath, bool bDark)
{
    const KSyntaxHighlighting::Definition definition = Repository().definitionForFileName(sPath);
    if ( !definition.isValid() )
    {
        return QList<QList<CFormatRun>>(lines.size());
    }
    CRunCollector collector;
    collector.setDefinition(definition);
    collector.setTheme(Repository().defaultTheme(bDark ? KSyntaxHighlighting::Repository::DarkTheme : KSyntaxHighlighting::Repository::LightTheme));
    return collector.Lines(lines);
}
