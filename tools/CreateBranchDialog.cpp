#include "CreateBranchDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QSettings>
#include <QVBoxLayout>

#include "ChooseVersionBox.h"
#include "RunDialog.h"
#include "git_util.h"

static bool RefExists(const QString &sTop, const QString &sRef)
{
    return git_util::Run(sTop, {"show-ref", "--verify", "--quiet", sRef}).m_bOk;
}

CCreateBranchDialog::CCreateBranchDialog(const QString &sTop, const QString &sTitlePath, const QString &sRevision)
    : m_sTop(sTop)
{
    setWindowTitle(tr("%1 - Create Branch").arg(sTitlePath));

    m_pName = new QLineEdit;
    auto *pNameBox = new QGroupBox(tr("&Name"));
    auto *pNameRow = new QHBoxLayout(pNameBox);
    pNameRow->addWidget(new QLabel(tr("Branch:")));
    pNameRow->addWidget(m_pName, 1);

    m_pVersion = new CChooseVersionBox(tr("Base On"), m_sTop, true, *this);

    m_pTrack = new QCheckBox(tr("Trac&k"));
    m_pTrack->setTristate(true);
    m_pTrack->setCheckState(Qt::PartiallyChecked);
    m_pTrack->setToolTip(tr("Checked: --track. Not checked: --no-track. The third state: the default of git."));
    m_pForce = new QCheckBox(tr("&Force"));
    m_pForce->setToolTip(tr("Create the branch also when a branch with the same name exists (git branch -f)."));
    m_pSwitch = new QCheckBox(tr("&Switch to new branch"));
    // TortoiseGit keeps "Switch to new branch" as the user set it the last time.
    m_pSwitch->setChecked(QSettings().value(QStringLiteral("branch/switch"), false).toBool());
    auto *pOptionBox = new QGroupBox(tr("Options"));
    auto *pOptions = new QHBoxLayout(pOptionBox);
    pOptions->addWidget(m_pTrack);
    pOptions->addWidget(m_pForce);
    pOptions->addWidget(m_pSwitch);
    pOptions->addStretch();

    m_pDescription = new QPlainTextEdit;
    m_pDescription->setFixedHeight(4 * m_pDescription->fontMetrics().height());
    auto *pDescriptionBox = new QGroupBox(tr("&Description"));
    auto *pDescriptionLayout = new QVBoxLayout(pDescriptionBox);
    pDescriptionLayout->addWidget(m_pDescription);

    auto *pButtons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *pLayout = new QVBoxLayout(this);
    pLayout->addWidget(pNameBox);
    pLayout->addWidget(m_pVersion);
    pLayout->addWidget(pOptionBox);
    pLayout->addWidget(pDescriptionBox);
    pLayout->addStretch();
    pLayout->addWidget(pButtons);

    resize(560, 460);
    restoreGeometry(QSettings().value(QStringLiteral("branch/geometry")).toByteArray());

    connect(m_pVersion, &CChooseVersionBox::changed, this, &CCreateBranchDialog::OnVersionChanged);
    connect(m_pName, &QLineEdit::textEdited, this, &CCreateBranchDialog::OnNameEdited);
    connect(pButtons, &QDialogButtonBox::accepted, this, &CCreateBranchDialog::Create);
    connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    // As in TortoiseGit, the base starts with HEAD; the log dialog gives a commit.
    m_pVersion->Start(sRevision);
    m_pName->setFocus();
}

CCreateBranchDialog::~CCreateBranchDialog()
{
    QSettings().setValue(QStringLiteral("branch/geometry"), saveGeometry());
}

void CCreateBranchDialog::OnVersionChanged()
{
    // Only a branch from a remote branch can track it.
    const bool bRemote = m_pVersion->IsRemoteBranch();
    m_pTrack->setEnabled(bRemote);
    if ( !bRemote )
    {
        return;
    }
    // TortoiseGit proposes the name of the remote branch when the name is empty or is the proposal for the last remote branch.
    const QString sProposal = m_pVersion->Version().section(QLatin1Char('/'), 2);
    if ( m_pName->text().trimmed().isEmpty() || m_pName->text() == m_sProposal )
    {
        m_pName->setText(sProposal);
    }
    m_sProposal = sProposal;
}

void CCreateBranchDialog::OnNameEdited(const QString &sName)
{
    // As in TortoiseGit: a branch with another name than the remote branch does not track it.
    if ( m_pVersion->IsRemoteBranch() && !m_pVersion->Version().endsWith(QLatin1Char('/') + sName) )
    {
        m_pTrack->setCheckState(Qt::Unchecked);
    }
}

void CCreateBranchDialog::Create()
{
    const QString sName = m_pName->text().trimmed();
    if ( !git_util::Run(m_sTop, {"check-ref-format", "--branch", sName}).m_bOk )
    {
        QMessageBox::warning(this, windowTitle(), tr("\"%1\" is not a valid branch name.").arg(sName));
        return;
    }
    // The commit field is the only editable field of the base.
    if ( m_pVersion->Version().isEmpty() )
    {
        QMessageBox::warning(this, windowTitle(), tr("Please enter a commit."));
        return;
    }
    if ( !m_pForce->isChecked() && RefExists(m_sTop, QStringLiteral("refs/heads/") + sName) )
    {
        // As in TortoiseGit: git cannot move the current branch with "Force".
        const bool bCurrent = git_util::Text(m_sTop, {"branch", "--show-current"}) == sName;
        QMessageBox::warning(this, windowTitle(), bCurrent
            ? tr("\"%1\" is the current branch: \"Force\" cannot move it. Use \"Reset\" to move the current branch.").arg(sName)
            : tr("A branch with the name \"%1\" exists already. Use a different name or set \"Force\".").arg(sName));
        return;
    }
    if ( RefExists(m_sTop, QStringLiteral("refs/tags/") + sName)
         && QMessageBox::question(this, windowTitle(), tr("A tag with the name \"%1\" exists: the short name will be ambiguous. Do you want to continue?").arg(sName)) != QMessageBox::Yes )
    {
        return;
    }
    QSettings().setValue(QStringLiteral("branch/switch"), m_pSwitch->isChecked());

    // The commands of TortoiseGit: the branch, its description, then the switch to it.
    QStringList branch{"branch"};
    if ( m_pForce->isChecked() )
    {
        branch << QStringLiteral("-f");
    }
    if ( m_pTrack->isEnabled() && m_pTrack->checkState() != Qt::PartiallyChecked )
    {
        branch << (m_pTrack->isChecked() ? QStringLiteral("--track") : QStringLiteral("--no-track"));
    }
    branch << QStringLiteral("--") << sName << m_pVersion->GitRef();
    QList<QStringList> commands{branch};
    const QString sDescription = m_pDescription->toPlainText().trimmed();
    if ( !sDescription.isEmpty() )
    {
        commands << QStringList{"config", QStringLiteral("branch.%1.description").arg(sName), sDescription};
    }
    if ( m_pSwitch->isChecked() )
    {
        commands << QStringList{"checkout", "--end-of-options", sName, "--"};
    }
    CRunDialog runDialog(m_sTop, commands, *this);
    if ( runDialog.exec() == QDialog::Accepted )
    {
        accept();
    }
}
