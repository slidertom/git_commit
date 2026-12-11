#include "diff_window.h"

#include <QDialog>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QSyntaxHighlighter>
#include <QVBoxLayout>

// Gives each line of a unified diff the colour of its type.
class CDiffHighlighter final : public QSyntaxHighlighter
{
// Construction/Destruction
public:
    using QSyntaxHighlighter::QSyntaxHighlighter;

// Operations
protected:
    void highlightBlock(const QString &sText) override;
};

void CDiffHighlighter::highlightBlock(const QString &sText)
{
    QTextCharFormat format;
    if ( sText.startsWith(QLatin1String("diff ")) || sText.startsWith(QLatin1String("+++")) || sText.startsWith(QLatin1String("---")) )
    {
        format.setFontWeight(QFont::Bold);
    }
    else if ( sText.startsWith(QLatin1Char('+')) )
    {
        format.setBackground(QColor(210, 255, 210));
    }
    else if ( sText.startsWith(QLatin1Char('-')) )
    {
        format.setBackground(QColor(255, 215, 215));
    }
    else if ( sText.startsWith(QLatin1String("@@")) )
    {
        format.setForeground(QColor(0, 90, 160));
    }
    setFormat(0, sText.length(), format);
}

void diff_window::Show(const QString &sTitle, const QString &sDiff, QWidget &parent)
{
    auto *pWindow = new QDialog(&parent);
    pWindow->setAttribute(Qt::WA_DeleteOnClose);
    pWindow->setWindowFlags(pWindow->windowFlags() | Qt::WindowMinMaxButtonsHint);
    pWindow->setWindowTitle(sTitle);

    auto *pText = new QPlainTextEdit(sDiff);
    pText->setReadOnly(true);
    pText->setLineWrapMode(QPlainTextEdit::NoWrap);
    pText->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    new CDiffHighlighter(pText->document());

    auto *pLayout = new QVBoxLayout(pWindow);
    pLayout->setContentsMargins(0, 0, 0, 0);
    pLayout->addWidget(pText);

    pWindow->resize(900, 650);
    pWindow->show();
}
