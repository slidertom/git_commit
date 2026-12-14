#include "SwitchDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLineEdit>
#include <QMessageBox>
#include <QRadioButton>
#include <QSettings>
#include <QToolButton>
#include <QVBoxLayout>

#include "RefBrowseDialog.h"
#include "RunDialog.h"
#include "git_util.h"

// The branch list names a remote branch as TortoiseGit does: "remotes/<remote>/<branch>".
static const QLatin1String REMOTES_PREFIX("remotes/");

// TortoiseGit names the new branch for a commit with the short hash of 8 characters.
static constexpr int SHORT_HASH_LENGTH = 8;

static bool RefExists(const QString &sTop, const QString &sRef)
{
    return git_util::Run(sTop, {"show-ref", "--verify", "--quiet", sRef}).m_bOk;
}

CSwitchDialog::CSwitchDialog(const QString &sTop, const QString &sTitlePath, const QString &sRevision)
    : m_sTop(sTop)
{
    setWindowTitle(tr("%1 - Switch/Checkout").arg(sTitlePath));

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
    m_pBranch->setCurrentText(git_util::Text(m_sTop, {"branch", "--show-current"}));
    m_pTag = new QComboBox;
    m_pTag->addItems(git_util::Lines(m_sTop, {"for-each-ref", "--format=%(refname:short)", "refs/tags"}));
    // A repository without tags.
    m_pTagChoice->setEnabled(m_pTag->count() > 0);
    m_pCommit = new QComboBox;
    m_pCommit->setEditable(true);
    m_pCommit->setEditText(sRevision);
    m_pBrowse = new QToolButton;
    m_pBrowse->setText(QStringLiteral("..."));
    m_pBrowse->setToolTip(tr("Browse References"));
    m_pChooseCommit = new QToolButton;
    m_pChooseCommit->setText(QStringLiteral("..."));
    m_pChooseCommit->setToolTip(tr("Select a revision in the log"));

    auto *pSwitchTo = new QGroupBox(tr("Switch To"));
    auto *pChoices = new QGridLayout(pSwitchTo);
    pChoices->addWidget(m_pBranchChoice, 0, 0);
    pChoices->addWidget(m_pBranch, 0, 1);
    pChoices->addWidget(m_pBrowse, 0, 2);
    pChoices->addWidget(m_pTagChoice, 1, 0);
    pChoices->addWidget(m_pTag, 1, 1);
    pChoices->addWidget(m_pCommitChoice, 2, 0);
    pChoices->addWidget(m_pCommit, 2, 1);
    pChoices->addWidget(m_pChooseCommit, 2, 2);
    pChoices->setColumnStretch(1, 1);

    m_pNewBranch = new QCheckBox(tr("Create &New Branch"));
    m_pNewBranchName = new QLineEdit;
    m_pForce = new QCheckBox(tr("Overwrite working tree changes (&force)"));
    m_pMerge = new QCheckBox(tr("&Merge"));
    m_pMerge->setToolTip(tr("Merge the original branch, the changes of the working tree and the branch to switch to (git checkout --merge)."));
    m_pTrack = new QCheckBox(tr("T&rack"));
    m_pTrack->setTristate(true);
    m_pTrack->setToolTip(tr("Checked: --track. Not checked: --no-track. The third state: the default of git."));
    m_pOverride = new QCheckBox(tr("&Override branch if exists"));
    m_pOverride->setToolTip(tr("Create the branch also when a branch with the same name exists (git checkout -B)."));

    auto *pOptionBox = new QGroupBox(tr("Option"));
    auto *pOptions = new QGridLayout(pOptionBox);
    pOptions->addWidget(m_pNewBranch, 0, 0);
    pOptions->addWidget(m_pNewBranchName, 0, 1, 1, 2);
    pOptions->addWidget(m_pForce, 1, 0, 1, 2);
    pOptions->addWidget(m_pMerge, 1, 2);
    pOptions->addWidget(m_pTrack, 2, 0);
    pOptions->addWidget(m_pOverride, 3, 0, 1, 3);
    pOptions->setColumnStretch(1, 1);

    auto *pButtons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *pLayout = new QVBoxLayout(this);
    pLayout->addWidget(pSwitchTo);
    pLayout->addWidget(pOptionBox);
    pLayout->addStretch();
    pLayout->addWidget(pButtons);

    resize(560, 400);
    restoreGeometry(QSettings().value(QStringLiteral("switch/geometry")).toByteArray());

    for (QRadioButton *pChoice : {m_pBranchChoice, m_pTagChoice, m_pCommitChoice})
    {
        connect(pChoice, &QRadioButton::toggled, this, [this](bool bChecked)
        {
            // The radio button that goes off also sends the signal.
            if ( bChecked )
            {
                OnChoiceChanged();
            }
        });
    }
    connect(m_pBranch, &QComboBox::currentTextChanged, this, &CSwitchDialog::OnChoiceChanged);
    connect(m_pTag, &QComboBox::currentTextChanged, this, &CSwitchDialog::OnChoiceChanged);
    connect(m_pCommit, &QComboBox::editTextChanged, this, &CSwitchDialog::OnChoiceChanged);
    connect(m_pNewBranch, &QCheckBox::toggled, this, &CSwitchDialog::UpdateBranchOptions);
    connect(m_pNewBranchName, &QLineEdit::textEdited, this, &CSwitchDialog::OnNewBranchEdited);
    connect(m_pBrowse, &QToolButton::clicked, this, &CSwitchDialog::BrowseReferences);
    connect(m_pChooseCommit, &QToolButton::clicked, this, &CSwitchDialog::ChooseCommit);
    connect(&m_logProc, &QProcess::finished, this, &CSwitchDialog::OnLogFinished);
    connect(pButtons, &QDialogButtonBox::accepted, this, &CSwitchDialog::Switch);
    connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    // As in TortoiseGit, the dialog starts with the branch; the log dialog gives a commit.
    (sRevision.isEmpty() ? m_pBranchChoice : m_pCommitChoice)->setChecked(true);
    m_pNewBranch->setFocus();
}

CSwitchDialog::~CSwitchDialog()
{
    QSettings().setValue(QStringLiteral("switch/geometry"), saveGeometry());
    // The log dialog of the "..." button must not call OnLogFinished while the members are destroyed.
    m_logProc.disconnect(this);
    git_util::Stop(m_logProc);
}

QString CSwitchDialog::Version() const
{
    if ( m_pBranchChoice->isChecked() )
    {
        return m_pBranch->currentText();
    }
    return m_pTagChoice->isChecked() ? m_pTag->currentText() : m_pCommit->currentText().trimmed();
}

bool CSwitchDialog::IsRemoteBranch() const
{
    return m_pBranchChoice->isChecked() && m_pBranch->currentText().startsWith(REMOTES_PREFIX);
}

// The proposal of TortoiseGit for the new branch after each change of the branch, the tag or the commit.
void CSwitchDialog::OnChoiceChanged()
{
    m_pBranch->setEnabled(m_pBranchChoice->isChecked());
    m_pBrowse->setEnabled(m_pBranchChoice->isChecked());
    m_pTag->setEnabled(m_pTagChoice->isChecked());
    m_pCommit->setEnabled(m_pCommitChoice->isChecked());
    m_pChooseCommit->setEnabled(m_pCommitChoice->isChecked());

    const QString sVersion = Version();
    if ( IsRemoteBranch() )
    {
        // A remote branch: a new local branch with its name, and the tracking default of git.
        m_pNewBranchName->setText(sVersion.section(QLatin1Char('/'), 2));
        m_pNewBranch->setChecked(true);
        m_pTrack->setCheckState(Qt::PartiallyChecked);
    }
    else
    {
        m_pNewBranchName->setText(QStringLiteral("Branch_") + (m_pCommitChoice->isChecked() ? sVersion.left(SHORT_HASH_LENGTH) : sVersion));
        // TortoiseGit keeps "Create New Branch" for a commit and for a tag as the user set it the last time.
        const QSettings settings;
        m_pNewBranch->setChecked((m_pCommitChoice->isChecked() && settings.value(QStringLiteral("switch/newBranchForCommit"), false).toBool())
                                 || (m_pTagChoice->isChecked() && settings.value(QStringLiteral("switch/newBranchForTag"), false).toBool()));
        m_pTrack->setCheckState(Qt::Unchecked);
    }
    UpdateBranchOptions();
}

void CSwitchDialog::UpdateBranchOptions()
{
    const bool bNewBranch = m_pNewBranch->isChecked();
    m_pNewBranchName->setEnabled(bNewBranch);
    m_pOverride->setEnabled(bNewBranch);
    // Only a new branch from a remote branch can track it.
    m_pTrack->setEnabled(bNewBranch && IsRemoteBranch());
    if ( !bNewBranch )
    {
        m_pOverride->setChecked(false);
        m_pTrack->setCheckState(Qt::Unchecked);
    }
}

void CSwitchDialog::OnNewBranchEdited(const QString &sName)
{
    // As in TortoiseGit: a new branch with another name than the remote branch does not track it.
    if ( IsRemoteBranch() && !m_pBranch->currentText().endsWith(QLatin1Char('/') + sName) )
    {
        m_pTrack->setCheckState(Qt::Unchecked);
    }
}

void CSwitchDialog::BrowseReferences()
{
    CRefBrowseDialog dialog(m_sTop, *this);
    if ( dialog.exec() == QDialog::Accepted )
    {
        m_pBranch->setCurrentText(dialog.SelectedBranch());
    }
}

void CSwitchDialog::ChooseCommit()
{
    // As in TortoiseGit, "..." opens the log; in its select mode, the log dialog writes the selected revision to its output.
    setEnabled(false);
    m_logProc.start(QCoreApplication::applicationDirPath() + QStringLiteral("/git-log-dialog"), {QStringLiteral("--select"), m_sTop});
}

void CSwitchDialog::OnLogFinished()
{
    setEnabled(true);
    const QString sRevision = QString::fromLatin1(m_logProc.readAllStandardOutput()).trimmed();
    // Cancel in the log dialog gives no revision.
    if ( !sRevision.isEmpty() )
    {
        m_pCommit->setEditText(sRevision);
    }
}

void CSwitchDialog::Switch()
{
    const QString sVersion = Version();
    // The commit field is the only editable field.
    if ( sVersion.isEmpty() )
    {
        QMessageBox::warning(this, windowTitle(), tr("Please enter a commit."));
        return;
    }
    const bool bNewBranch = m_pNewBranch->isChecked();
    const QString sNewBranch = m_pNewBranchName->text().trimmed();
    if ( bNewBranch )
    {
        if ( !git_util::Run(m_sTop, {"check-ref-format", "--branch", sNewBranch}).m_bOk )
        {
            QMessageBox::warning(this, windowTitle(), tr("\"%1\" is not a valid branch name.").arg(sNewBranch));
            return;
        }
        if ( !m_pOverride->isChecked() && RefExists(m_sTop, QStringLiteral("refs/heads/") + sNewBranch) )
        {
            QMessageBox::warning(this, windowTitle(), tr("A branch with the name \"%1\" exists already. Use a different name or set \"Override branch if exists\".").arg(sNewBranch));
            return;
        }
        if ( RefExists(m_sTop, QStringLiteral("refs/tags/") + sNewBranch)
             && QMessageBox::question(this, windowTitle(), tr("A tag with the name \"%1\" exists: the short name will be ambiguous. Do you want to continue?").arg(sNewBranch)) != QMessageBox::Yes )
        {
            return;
        }
    }
    if ( m_pCommitChoice->isChecked() || m_pTagChoice->isChecked() )
    {
        QSettings().setValue(m_pCommitChoice->isChecked() ? QStringLiteral("switch/newBranchForCommit") : QStringLiteral("switch/newBranchForTag"), bNewBranch);
    }

    // The command of TortoiseGit.
    QStringList args{"checkout"};
    if ( m_pForce->isChecked() )
    {
        args << QStringLiteral("-f");
    }
    if ( bNewBranch )
    {
        if ( m_pTrack->checkState() != Qt::PartiallyChecked )
        {
            args << (m_pTrack->isChecked() ? QStringLiteral("--track") : QStringLiteral("--no-track"));
        }
        args << (m_pOverride->isChecked() ? QStringLiteral("-B") : QStringLiteral("-b")) << sNewBranch;
    }
    if ( m_pMerge->isChecked() )
    {
        args << QStringLiteral("--merge");
    }
    // git names a remote branch "<remote>/<branch>". A tag gets its full name: a branch with the same name must not count.
    QString sRef = sVersion;
    if ( IsRemoteBranch() )
    {
        sRef = sVersion.mid(REMOTES_PREFIX.size());
    }
    else if ( m_pTagChoice->isChecked() )
    {
        sRef = QStringLiteral("refs/tags/") + sVersion;
    }
    args << QStringLiteral("--end-of-options") << sRef << QStringLiteral("--");

    CRunDialog runDialog(m_sTop, {args}, *this);
    if ( runDialog.exec() == QDialog::Accepted )
    {
        accept();
    }
}
