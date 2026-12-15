#include "SwitchDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLineEdit>
#include <QMessageBox>
#include <QSettings>
#include <QVBoxLayout>

#include "ChooseVersionBox.h"
#include "RunDialog.h"
#include "git_util.h"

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
    m_pVersion = new CChooseVersionBox(tr("Switch To"), m_sTop, false, *this);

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
    pLayout->addWidget(m_pVersion);
    pLayout->addWidget(pOptionBox);
    pLayout->addStretch();
    pLayout->addWidget(pButtons);

    resize(560, 400);
    restoreGeometry(QSettings().value(QStringLiteral("switch/geometry")).toByteArray());

    connect(m_pVersion, &CChooseVersionBox::changed, this, &CSwitchDialog::OnVersionChanged);
    connect(m_pNewBranch, &QCheckBox::toggled, this, &CSwitchDialog::UpdateBranchOptions);
    connect(m_pNewBranchName, &QLineEdit::textEdited, this, &CSwitchDialog::OnNewBranchEdited);
    connect(pButtons, &QDialogButtonBox::accepted, this, &CSwitchDialog::Switch);
    connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    // As in TortoiseGit, the dialog starts with the branch; the log dialog gives a commit.
    m_pVersion->Start(sRevision);
    m_pNewBranch->setFocus();
}

CSwitchDialog::~CSwitchDialog()
{
    QSettings().setValue(QStringLiteral("switch/geometry"), saveGeometry());
}

// The proposal of TortoiseGit for the new branch after each change of the branch, the tag or the commit.
void CSwitchDialog::OnVersionChanged()
{
    const QString sVersion = m_pVersion->Version();
    if ( m_pVersion->IsRemoteBranch() )
    {
        // A remote branch: a new local branch with its name, and the tracking default of git.
        m_pNewBranchName->setText(sVersion.section(QLatin1Char('/'), 2));
        m_pNewBranch->setChecked(true);
        m_pTrack->setCheckState(Qt::PartiallyChecked);
    }
    else
    {
        m_pNewBranchName->setText(QStringLiteral("Branch_") + (m_pVersion->IsCommit() ? sVersion.left(SHORT_HASH_LENGTH) : sVersion));
        // TortoiseGit keeps "Create New Branch" for a commit and for a tag as the user set it the last time.
        const QSettings settings;
        m_pNewBranch->setChecked((m_pVersion->IsCommit() && settings.value(QStringLiteral("switch/newBranchForCommit"), false).toBool())
                                 || (m_pVersion->IsTag() && settings.value(QStringLiteral("switch/newBranchForTag"), false).toBool()));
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
    m_pTrack->setEnabled(bNewBranch && m_pVersion->IsRemoteBranch());
    if ( !bNewBranch )
    {
        m_pOverride->setChecked(false);
        m_pTrack->setCheckState(Qt::Unchecked);
    }
}

void CSwitchDialog::OnNewBranchEdited(const QString &sName)
{
    // As in TortoiseGit: a new branch with another name than the remote branch does not track it.
    if ( m_pVersion->IsRemoteBranch() && !m_pVersion->Version().endsWith(QLatin1Char('/') + sName) )
    {
        m_pTrack->setCheckState(Qt::Unchecked);
    }
}

void CSwitchDialog::Switch()
{
    const QString sVersion = m_pVersion->Version();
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
    if ( m_pVersion->IsCommit() || m_pVersion->IsTag() )
    {
        QSettings().setValue(m_pVersion->IsCommit() ? QStringLiteral("switch/newBranchForCommit") : QStringLiteral("switch/newBranchForTag"), bNewBranch);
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
    args << QStringLiteral("--end-of-options") << m_pVersion->GitRef() << QStringLiteral("--");

    CRunDialog runDialog(m_sTop, {args}, *this);
    if ( runDialog.exec() == QDialog::Accepted )
    {
        accept();
    }
}
