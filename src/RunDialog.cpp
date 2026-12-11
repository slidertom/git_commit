#include "RunDialog.h"

#include <QFontDatabase>
#include <QHBoxLayout>
#include <QPlainTextEdit>
#include <QPushButton>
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
        if ( m_proc.state() != QProcess::NotRunning )
        {
            m_proc.kill();
            return;
        }
        reject();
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

void CRunDialog::AppendText(const QString &sText)
{
    m_pOutput->moveCursor(QTextCursor::End);
    m_pOutput->insertPlainText(sText);
}

void CRunDialog::OnFinished(int nExitCode)
{
    if ( nExitCode == 0 && !m_commands.isEmpty() )
    {
        AppendText(QStringLiteral("\n"));
        StartNext();
        return;
    }

    m_bSuccess = nExitCode == 0;
    m_pOutput->appendHtml(m_bSuccess
        ? tr("<b style=\"color:#0000c0\">Success</b>")
        : tr("<b style=\"color:#c00000\">git did not exit cleanly (exit code %1)</b>").arg(nExitCode));
    m_pButton->setText(tr("Close"));
}
