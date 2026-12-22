#include "RunDialog.h"

#include <QFontDatabase>
#include <QHBoxLayout>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include "git_util.h"

CRunDialog::CRunDialog(const QString &sTop, const QList<QStringList> &commands, QWidget &parent)
    : QDialog(&parent)
    , m_sTop(sTop)
    , m_commands(commands)
{
    setWindowTitle(tr("Git Command Progress"));

    m_pOutput = new QPlainTextEdit;
    m_pOutput->setReadOnly(true);
    m_pOutput->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_pButton = new QPushButton(tr("Abort"));

    auto *pButtons = new QHBoxLayout;
    pButtons->addStretch();
    pButtons->addWidget(m_pButton);
    auto *pLayout = new QVBoxLayout(this);
    pLayout->addWidget(m_pOutput);
    pLayout->addLayout(pButtons);
    resize(760, 420);

    m_proc.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_proc, &QProcess::readyRead, this, [this] { AppendText(QString::fromUtf8(m_proc.readAll())); });
    connect(&m_proc, &QProcess::finished, this, &CRunDialog::OnFinished);
    connect(m_pButton, &QPushButton::clicked, this, [this]
    {
        if ( m_proc.state() == QProcess::NotRunning )
        {
            reject();
            return;
        }
        // As TortoiseGit: first a signal that git handles, so it removes its lock files (.git/index.lock); a kill
        // only when git still runs after 10 s.
        m_bAborted = true;
        m_pButton->setEnabled(false);
        m_pButton->setText(tr("Aborting..."));
        m_proc.terminate();
        QTimer::singleShot(10000, this, [this]
        {
            if ( m_proc.state() != QProcess::NotRunning )
            {
                m_proc.kill();
            }
        });
    });

    StartNext();
}

void CRunDialog::reject()
{
    // While git runs, only "Abort" stops it: a close of the window does not.
    if ( m_proc.state() != QProcess::NotRunning )
    {
        return;
    }
    done(m_bSuccess ? QDialog::Accepted : QDialog::Rejected);
}

void CRunDialog::StartNext()
{
    const QStringList args = m_commands.takeFirst();
    AppendText(QStringLiteral("git ") + args.join(QLatin1Char(' ')) + QLatin1Char('\n'));
    git_util::Start(m_proc, m_sTop, args);
}

// git writes the progress of a push or a fetch as one line that "\r" starts again, as on a terminal.
void CRunDialog::AppendText(const QString &sText)
{
    QTextCursor cursor = m_pOutput->textCursor();
    cursor.movePosition(QTextCursor::End);
    const QStringList parts = sText.split(QLatin1Char('\r'));
    for (qsizetype i = 0; i < parts.size(); ++i)
    {
        // A "\r" comes before each part after the first one.
        if ( i > 0 )
        {
            m_bLineEnded = true;
        }
        const QString &sPart = parts[i];
        if ( sPart.isEmpty() )
        {
            continue;
        }
        if ( m_bLineEnded && !sPart.startsWith(QLatin1Char('\n')) )
        {
            cursor.movePosition(QTextCursor::StartOfBlock, QTextCursor::KeepAnchor);
            cursor.removeSelectedText();
        }
        m_bLineEnded = false;
        cursor.insertText(sPart);
    }
    m_pOutput->setTextCursor(cursor);
}

void CRunDialog::OnFinished(int nExitCode)
{
    // After Abort no next command starts, also when the last one ended without an error.
    if ( nExitCode == 0 && !m_bAborted && !m_commands.isEmpty() )
    {
        AppendText(QStringLiteral("\n"));
        StartNext();
        return;
    }

    m_bSuccess = nExitCode == 0 && !m_bAborted;
    if ( m_bAborted )
    {
        m_pOutput->appendHtml(tr("<b style=\"color:#c00000\">Aborted by the user</b>"));
    }
    else
    {
        m_pOutput->appendHtml(m_bSuccess
            ? tr("<b style=\"color:#0000c0\">Success</b>")
            : tr("<b style=\"color:#c00000\">git did not exit cleanly (exit code %1)</b>").arg(nExitCode));
    }
    // appendHtml does not scroll: the result line is the last line and must be visible.
    m_pOutput->moveCursor(QTextCursor::End);
    m_pOutput->ensureCursorVisible();
    m_pButton->setText(tr("Close"));
    m_pButton->setEnabled(true);
}
