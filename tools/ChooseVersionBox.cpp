#include "ChooseVersionBox.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QGridLayout>
#include <QRadioButton>
#include <QToolButton>

#include "RefBrowseDialog.h"
#include "git_util.h"

// The branch list names a remote branch as TortoiseGit does: "remotes/<remote>/<branch>".
static const QLatin1String REMOTES_PREFIX("remotes/");

CChooseVersionBox::CChooseVersionBox(const QString &sTitle, const QString &sTop, bool bHead, QWidget &parent)
    : QGroupBox(sTitle, &parent)
    , m_sTop(sTop)
{
    const QString sCurrentBranch = git_util::Text(m_sTop, {"branch", "--show-current"});
    m_pHeadChoice = new QRadioButton(tr("&HEAD (%1)").arg(sCurrentBranch.isEmpty() ? tr("detached") : sCurrentBranch));
    m_pHeadChoice->setVisible(bHead);
    m_pBranchChoice = new QRadioButton(tr("&Branch"));
    m_pTagChoice = new QRadioButton(tr("&Tag"));
    m_pCommitChoice = new QRadioButton(tr("&Commit"));
    m_pBranch = new QComboBox;
    m_pBranch->addItems(git_util::Lines(m_sTop, {"for-each-ref", "--format=%(refname:short)", "refs/heads"}));
    for (const QString &sBranch : git_util::Lines(m_sTop, {"for-each-ref", "--format=%(refname:lstrip=1)", "refs/remotes"}))
    {
        // <remote>/HEAD is a symbolic ref, not a branch.
        if ( !sBranch.endsWith(QLatin1String("/HEAD")) )
        {
            m_pBranch->addItem(sBranch);
        }
    }
    // The current branch; a detached HEAD has none, and the list starts with its first branch.
    m_pBranch->setCurrentText(sCurrentBranch);
    m_pTag = new QComboBox;
    m_pTag->addItems(git_util::Lines(m_sTop, {"for-each-ref", "--format=%(refname:short)", "refs/tags"}));
    // A repository without tags.
    m_pTagChoice->setEnabled(m_pTag->count() > 0);
    m_pCommit = new QComboBox;
    m_pCommit->setEditable(true);
    m_pBrowse = new QToolButton;
    m_pBrowse->setText(QStringLiteral("..."));
    m_pBrowse->setToolTip(tr("Browse References"));
    m_pChooseCommit = new QToolButton;
    m_pChooseCommit->setText(QStringLiteral("..."));
    m_pChooseCommit->setToolTip(tr("Select a revision in the log"));

    auto *pGrid = new QGridLayout(this);
    pGrid->addWidget(m_pHeadChoice, 0, 0, 1, 3);
    pGrid->addWidget(m_pBranchChoice, 1, 0);
    pGrid->addWidget(m_pBranch, 1, 1);
    pGrid->addWidget(m_pBrowse, 1, 2);
    pGrid->addWidget(m_pTagChoice, 2, 0);
    pGrid->addWidget(m_pTag, 2, 1);
    pGrid->addWidget(m_pCommitChoice, 3, 0);
    pGrid->addWidget(m_pCommit, 3, 1);
    pGrid->addWidget(m_pChooseCommit, 3, 2);
    pGrid->setColumnStretch(1, 1);

    for (QRadioButton *pChoice : {m_pHeadChoice, m_pBranchChoice, m_pTagChoice, m_pCommitChoice})
    {
        connect(pChoice, &QRadioButton::toggled, this, [this](bool bChecked)
        {
            // The radio button that goes off also sends the signal.
            if ( bChecked )
            {
                UpdateEnabled();
                emit changed();
            }
        });
    }
    connect(m_pBranch, &QComboBox::currentTextChanged, this, &CChooseVersionBox::changed);
    connect(m_pTag, &QComboBox::currentTextChanged, this, &CChooseVersionBox::changed);
    connect(m_pCommit, &QComboBox::editTextChanged, this, &CChooseVersionBox::changed);
    connect(m_pBrowse, &QToolButton::clicked, this, &CChooseVersionBox::BrowseReferences);
    connect(m_pChooseCommit, &QToolButton::clicked, this, &CChooseVersionBox::ChooseCommit);
    connect(&m_logProc, &QProcess::finished, this, &CChooseVersionBox::OnLogFinished);
}

CChooseVersionBox::~CChooseVersionBox()
{
    // The log dialog of the "..." button must not call OnLogFinished while the members are destroyed.
    m_logProc.disconnect(this);
    git_util::Stop(m_logProc);
}

void CChooseVersionBox::Start(const QString &sRevision)
{
    m_pCommit->setEditText(sRevision);
    if ( !sRevision.isEmpty() )
    {
        m_pCommitChoice->setChecked(true);
        return;
    }
    // Before the dialog shows, isVisible() is false for each widget: isHidden() tells the hidden HEAD choice.
    (m_pHeadChoice->isHidden() ? m_pBranchChoice : m_pHeadChoice)->setChecked(true);
}

bool CChooseVersionBox::IsTag() const
{
    return m_pTagChoice->isChecked();
}

bool CChooseVersionBox::IsCommit() const
{
    return m_pCommitChoice->isChecked();
}

bool CChooseVersionBox::IsRemoteBranch() const
{
    return m_pBranchChoice->isChecked() && m_pBranch->currentText().startsWith(REMOTES_PREFIX);
}

QString CChooseVersionBox::Version() const
{
    if ( m_pHeadChoice->isChecked() )
    {
        return QStringLiteral("HEAD");
    }
    if ( m_pBranchChoice->isChecked() )
    {
        return m_pBranch->currentText();
    }
    return m_pTagChoice->isChecked() ? m_pTag->currentText() : m_pCommit->currentText().trimmed();
}

QString CChooseVersionBox::GitRef() const
{
    if ( IsRemoteBranch() )
    {
        return Version().mid(REMOTES_PREFIX.size());
    }
    return IsTag() ? QStringLiteral("refs/tags/") + Version() : Version();
}

void CChooseVersionBox::UpdateEnabled()
{
    m_pBranch->setEnabled(m_pBranchChoice->isChecked());
    m_pBrowse->setEnabled(m_pBranchChoice->isChecked());
    m_pTag->setEnabled(m_pTagChoice->isChecked());
    m_pCommit->setEnabled(m_pCommitChoice->isChecked());
    m_pChooseCommit->setEnabled(m_pCommitChoice->isChecked());
}

void CChooseVersionBox::BrowseReferences()
{
    CRefBrowseDialog dialog(m_sTop, *this);
    if ( dialog.exec() == QDialog::Accepted )
    {
        m_pBranch->setCurrentText(dialog.SelectedBranch());
    }
}

void CChooseVersionBox::ChooseCommit()
{
    // As in TortoiseGit, "..." opens the log; in its select mode, the log dialog writes the selected revision to its output.
    window()->setEnabled(false);
    m_logProc.start(QCoreApplication::applicationDirPath() + QStringLiteral("/git-log-dialog"), {QStringLiteral("--select"), m_sTop});
}

void CChooseVersionBox::OnLogFinished()
{
    window()->setEnabled(true);
    const QString sRevision = QString::fromLatin1(m_logProc.readAllStandardOutput()).trimmed();
    // Cancel in the log dialog gives no revision.
    if ( !sRevision.isEmpty() )
    {
        m_pCommit->setEditText(sRevision);
    }
}
