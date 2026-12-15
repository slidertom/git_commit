#include "CreateBranchTagDialog.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QSettings>
#include <QVBoxLayout>

#include "ChooseVersionBox.h"
#include "RunDialog.h"
#include "git_util.h"

static bool RefExists(const QString &sTop, const QString &sRef)
{
    return git_util::Run(sTop, {"show-ref", "--verify", "--quiet", sRef}).m_bOk;
}

CCreateBranchTagDialog::CCreateBranchTagDialog(ENewRef nNewRef, const QString &sTop, const QString &sTitlePath, const QString &sRevision)
    : m_nNewRef(nNewRef)
    , m_sTop(sTop)
{
    const bool bTag = m_nNewRef == ENewRef::Tag;
    setWindowTitle((bTag ? tr("%1 - Create Tag") : tr("%1 - Create Branch")).arg(sTitlePath));

    m_pName = new QLineEdit;
    auto *pNameBox = new QGroupBox(tr("&Name"));
    auto *pNameRow = new QHBoxLayout(pNameBox);
    pNameRow->addWidget(new QLabel(bTag ? tr("Tag:") : tr("Branch:")));
    pNameRow->addWidget(m_pName, 1);

    m_pVersion = new CChooseVersionBox(tr("Base On"), m_sTop, true, *this);

    const QSettings settings;
    m_pTrack = new QCheckBox(tr("Trac&k"));
    m_pTrack->setTristate(true);
    m_pTrack->setCheckState(Qt::PartiallyChecked);
    m_pTrack->setToolTip(tr("Checked: --track. Not checked: --no-track. The third state: the default of git."));
    m_pForce = new QCheckBox(tr("&Force"));
    m_pForce->setToolTip(bTag ? tr("Create the tag also when a tag with the same name exists (git tag -f).")
                              : tr("Create the branch also when a branch with the same name exists (git branch -f)."));
    m_pSwitch = new QCheckBox(tr("&Switch to new branch"));
    m_pSign = new QCheckBox(tr("Si&gn"));
    m_pSign->setToolTip(tr("A tag signed with the key of user.signingkey (git tag -s)."));
    m_pPush = new QCheckBox(tr("&Push"));
    // TortoiseGit keeps "Switch to new branch" and "Push" as the user set them the last time.
    m_pSwitch->setChecked(settings.value(QStringLiteral("branch/switch"), false).toBool());
    m_pPush->setChecked(settings.value(QStringLiteral("tag/push"), false).toBool());
    // As in TortoiseGit: Track and Switch only for a branch, Sign and Push only for a tag; Sign needs a signing key.
    m_pTrack->setVisible(!bTag);
    m_pSwitch->setVisible(!bTag);
    m_pSign->setVisible(bTag);
    m_pPush->setVisible(bTag);
    m_pSign->setEnabled(!git_util::Text(m_sTop, {"config", "--get", "user.signingkey"}).isEmpty());
    auto *pOptionBox = new QGroupBox(tr("Options"));
    auto *pOptions = new QHBoxLayout(pOptionBox);
    for (QCheckBox *pBox : {m_pTrack, m_pForce, m_pSwitch, m_pSign, m_pPush})
    {
        pOptions->addWidget(pBox);
    }
    pOptions->addStretch();

    m_pMessage = new QPlainTextEdit;
    m_pMessage->setFixedHeight(4 * m_pMessage->fontMetrics().height());
    auto *pMessageBox = new QGroupBox(bTag ? tr("&Message") : tr("&Description"));
    auto *pMessageLayout = new QVBoxLayout(pMessageBox);
    pMessageLayout->addWidget(m_pMessage);

    auto *pButtons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *pLayout = new QVBoxLayout(this);
    pLayout->addWidget(pNameBox);
    pLayout->addWidget(m_pVersion);
    pLayout->addWidget(pOptionBox);
    pLayout->addWidget(pMessageBox);
    pLayout->addStretch();
    pLayout->addWidget(pButtons);

    resize(560, 460);
    restoreGeometry(settings.value(SettingsKey(QStringLiteral("geometry"))).toByteArray());

    connect(m_pVersion, &CChooseVersionBox::changed, this, &CCreateBranchTagDialog::OnVersionChanged);
    connect(m_pName, &QLineEdit::textEdited, this, &CCreateBranchTagDialog::OnNameEdited);
    connect(pButtons, &QDialogButtonBox::accepted, this, &CCreateBranchTagDialog::Create);
    connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    // As in TortoiseGit, the base starts with HEAD; the log dialog gives a commit.
    m_pVersion->Start(sRevision);
    m_pName->setFocus();
}

CCreateBranchTagDialog::~CCreateBranchTagDialog()
{
    QSettings().setValue(SettingsKey(QStringLiteral("geometry")), saveGeometry());
}

// The settings of the branch dialog and of the tag dialog are apart.
QString CCreateBranchTagDialog::SettingsKey(const QString &sName) const
{
    return (m_nNewRef == ENewRef::Tag ? QStringLiteral("tag/") : QStringLiteral("branch/")) + sName;
}

void CCreateBranchTagDialog::OnVersionChanged()
{
    // Only a branch from a remote branch can track it, and only a new branch gets the name of the remote branch.
    const bool bRemote = m_nNewRef == ENewRef::Branch && m_pVersion->IsRemoteBranch();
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

void CCreateBranchTagDialog::OnNameEdited(const QString &sName)
{
    // As in TortoiseGit: a branch with another name than the remote branch does not track it.
    if ( m_nNewRef == ENewRef::Branch && m_pVersion->IsRemoteBranch() && !m_pVersion->Version().endsWith(QLatin1Char('/') + sName) )
    {
        m_pTrack->setCheckState(Qt::Unchecked);
    }
}

void CCreateBranchTagDialog::Create()
{
    const bool bTag = m_nNewRef == ENewRef::Tag;
    const QString sName = m_pName->text().trimmed();
    const QString sMessage = m_pMessage->toPlainText().trimmed();
    // git signs only an annotated tag, which has a message.
    if ( bTag && m_pSign->isChecked() && sMessage.isEmpty() )
    {
        QMessageBox::warning(this, windowTitle(), tr("Please enter a message: a signed tag needs one."));
        return;
    }
    const QStringList checkName = bTag ? QStringList{"check-ref-format", QStringLiteral("refs/tags/") + sName} : QStringList{"check-ref-format", "--branch", sName};
    if ( !git_util::Run(m_sTop, checkName).m_bOk )
    {
        QMessageBox::warning(this, windowTitle(), (bTag ? tr("\"%1\" is not a valid tag name.") : tr("\"%1\" is not a valid branch name.")).arg(sName));
        return;
    }
    // The commit field is the only editable field of the base.
    if ( m_pVersion->Version().isEmpty() )
    {
        QMessageBox::warning(this, windowTitle(), tr("Please enter a commit."));
        return;
    }
    const QString sRef = (bTag ? QStringLiteral("refs/tags/") : QStringLiteral("refs/heads/")) + sName;
    const QString sOtherRef = (bTag ? QStringLiteral("refs/heads/") : QStringLiteral("refs/tags/")) + sName;
    if ( !m_pForce->isChecked() && RefExists(m_sTop, sRef) )
    {
        // As in TortoiseGit: git cannot move the current branch with "Force".
        const bool bCurrent = !bTag && git_util::Text(m_sTop, {"branch", "--show-current"}) == sName;
        QMessageBox::warning(this, windowTitle(), bCurrent
            ? tr("\"%1\" is the current branch: \"Force\" cannot move it. Use \"Reset\" to move the current branch.").arg(sName)
            : (bTag ? tr("A tag with the name \"%1\" exists already. Use a different name or set \"Force\".")
                    : tr("A branch with the name \"%1\" exists already. Use a different name or set \"Force\".")).arg(sName));
        return;
    }
    if ( RefExists(m_sTop, sOtherRef)
         && QMessageBox::question(this, windowTitle(), (bTag ? tr("A branch with the name \"%1\" exists: the short name will be ambiguous. Do you want to continue?")
                                                              : tr("A tag with the name \"%1\" exists: the short name will be ambiguous. Do you want to continue?")).arg(sName)) != QMessageBox::Yes )
    {
        return;
    }
    QSettings().setValue(bTag ? QStringLiteral("tag/push") : QStringLiteral("branch/switch"), bTag ? m_pPush->isChecked() : m_pSwitch->isChecked());

    // The commands of TortoiseGit. A branch: the branch, its description, then the switch to it. A tag: the tag, with its
    // message an annotated tag.
    QStringList create{bTag ? "tag" : "branch"};
    if ( m_pForce->isChecked() )
    {
        create << QStringLiteral("-f");
    }
    if ( bTag && m_pSign->isChecked() )
    {
        create << QStringLiteral("-s");
    }
    if ( bTag && !sMessage.isEmpty() )
    {
        create << QStringLiteral("-m") << sMessage;
    }
    if ( !bTag && m_pTrack->isEnabled() && m_pTrack->checkState() != Qt::PartiallyChecked )
    {
        create << (m_pTrack->isChecked() ? QStringLiteral("--track") : QStringLiteral("--no-track"));
    }
    create << QStringLiteral("--") << sName << m_pVersion->GitRef();
    QList<QStringList> commands{create};
    if ( !bTag && !sMessage.isEmpty() )
    {
        commands << QStringList{"config", QStringLiteral("branch.%1.description").arg(sName), sMessage};
    }
    if ( !bTag && m_pSwitch->isChecked() )
    {
        commands << QStringList{"checkout", "--end-of-options", sName, "--"};
    }
    CRunDialog runDialog(m_sTop, commands, *this);
    if ( runDialog.exec() != QDialog::Accepted )
    {
        return;
    }
    // As in TortoiseGit, "Push" opens the push dialog with the new tag.
    if ( bTag && m_pPush->isChecked() )
    {
        QProcess::startDetached(QCoreApplication::applicationDirPath() + QStringLiteral("/git-push-dialog"), {m_sTop, sRef});
    }
    accept();
}
