#include "PushDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QVBoxLayout>

#include "RemotesDialog.h"
#include "RunDialog.h"
#include "git_util.h"
#include "repository.h"
#include "widget_util.h"

using widget_util::IsOn;

// The name of the local branch in the "Local" list for a detached HEAD.
static const char *const DETACHED_HEAD = "HEAD";

CPushDialog::CPushDialog(const QString &sTop, const QString &sTitlePath, const QString &sLocalRef)
    : m_sTop(sTop)
{
    setWindowTitle(tr("%1 - Push").arg(sTitlePath));

    m_pLocalBranch = new QComboBox;
    m_pLocalBranch->addItems(git_util::Lines(m_sTop, {"for-each-ref", "--format=%(refname:short)", "refs/heads"}));
    const QString sCurrent = git_util::Text(m_sTop, {"branch", "--show-current"});
    if ( sCurrent.isEmpty() )
    {
        m_pLocalBranch->insertItem(0, QString::fromLatin1(DETACHED_HEAD));
    }
    m_pLocalBranch->setCurrentText(sCurrent.isEmpty() ? QString::fromLatin1(DETACHED_HEAD) : sCurrent);
    // As in TortoiseGit, "Push" of the Create Tag dialog gives the tag: the list of local branches does not have it.
    if ( !sLocalRef.isEmpty() )
    {
        m_pLocalBranch->insertItem(0, sLocalRef);
        m_pLocalBranch->setCurrentIndex(0);
    }
    m_pRemoteBranch = new QComboBox;
    m_pRemoteBranch->setEditable(true);
    m_pPushAll = new QCheckBox(tr("Push all branches"));
    auto *pRefGroup = new QGroupBox(tr("Ref"));
    auto *pRefLayout = new QGridLayout(pRefGroup);
    pRefLayout->addWidget(new QLabel(tr("Local:")), 0, 0);
    pRefLayout->addWidget(m_pLocalBranch, 0, 1);
    pRefLayout->addWidget(new QLabel(tr("Remote:")), 1, 0);
    pRefLayout->addWidget(m_pRemoteBranch, 1, 1);
    pRefLayout->addWidget(m_pPushAll, 2, 0, 1, 2);
    pRefLayout->setColumnStretch(1, 1);

    m_pRemoteMode = new QRadioButton(tr("Remote:"));
    m_pRemoteMode->setChecked(true);
    m_pRemote = new QComboBox;
    FillRemotes(QSettings().value(QStringLiteral("lastRemote/") + repository::SettingsKey(m_sTop)).toString());
    // As in TortoiseGit, "Manage" opens the remote settings of the repository.
    auto *pManage = new QPushButton(tr("Manage"));
    pManage->setAutoDefault(false);
    m_pUrlMode = new QRadioButton(tr("Arbitrary URL:"));
    m_pUrl = new QLineEdit;
    auto *pDestinationGroup = new QGroupBox(tr("Destination"));
    auto *pDestinationLayout = new QGridLayout(pDestinationGroup);
    pDestinationLayout->addWidget(m_pRemoteMode, 0, 0);
    pDestinationLayout->addWidget(m_pRemote, 0, 1);
    pDestinationLayout->addWidget(pManage, 0, 2);
    pDestinationLayout->addWidget(m_pUrlMode, 1, 0);
    pDestinationLayout->addWidget(m_pUrl, 1, 1, 1, 2);
    pDestinationLayout->setColumnStretch(1, 1);

    m_pForceWithLease = new QCheckBox(tr("Force with lease"));
    m_pForceWithLease->setToolTip(tr("--force-with-lease: overwrite the remote branch only when it is at the commit of your remote-tracking branch."));
    m_pForce = new QCheckBox(tr("Force"));
    m_pForce->setToolTip(tr("--force: overwrite the remote branch. Commits that only the remote has are lost."));
    m_pTags = new QCheckBox(tr("Include Tags"));
    m_pSetUpstream = new QCheckBox(tr("Set upstream/track remote branch"));
    m_pSetPushRemote = new QCheckBox(tr("Always push to the selected remote for this local branch"));
    m_pSetPushBranch = new QCheckBox(tr("Always push to the selected remote branch for this local branch"));
    m_pRecurseSubmodules = new QComboBox;
    m_pRecurseSubmodules->addItem(tr("None"), QStringLiteral("no"));
    m_pRecurseSubmodules->addItem(tr("Check"), QStringLiteral("check"));
    m_pRecurseSubmodules->addItem(tr("On-demand"), QStringLiteral("on-demand"));
    m_sConfigRecurse = git_util::Text(m_sTop, {"config", "--get", "push.recurseSubmodules"});
    if ( m_sConfigRecurse.isEmpty() )
    {
        m_sConfigRecurse = QStringLiteral("no");
    }
    m_pRecurseSubmodules->setCurrentIndex(m_pRecurseSubmodules->findData(m_sConfigRecurse));
    m_pPushOption = new QLineEdit;
    auto *pForceRow = new QHBoxLayout;
    pForceRow->addWidget(m_pForceWithLease);
    pForceRow->addWidget(m_pForce);
    pForceRow->addStretch(1);
    auto *pOptionsGroup = new QGroupBox(tr("Options"));
    auto *pOptionsLayout = new QGridLayout(pOptionsGroup);
    pOptionsLayout->addLayout(pForceRow, 0, 0, 1, 2);
    pOptionsLayout->addWidget(m_pTags, 1, 0, 1, 2);
    pOptionsLayout->addWidget(m_pSetUpstream, 2, 0, 1, 2);
    pOptionsLayout->addWidget(m_pSetPushRemote, 3, 0, 1, 2);
    pOptionsLayout->addWidget(m_pSetPushBranch, 4, 0, 1, 2);
    pOptionsLayout->addWidget(new QLabel(tr("Recurse submodule:")), 5, 0);
    pOptionsLayout->addWidget(m_pRecurseSubmodules, 5, 1, Qt::AlignLeft);
    pOptionsLayout->addWidget(new QLabel(tr("Push option:")), 6, 0);
    pOptionsLayout->addWidget(m_pPushOption, 6, 1);
    pOptionsLayout->setColumnStretch(1, 1);

    auto *pButtons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    auto *pLayout = new QVBoxLayout(this);
    pLayout->addWidget(pRefGroup);
    pLayout->addWidget(pDestinationGroup);
    pLayout->addWidget(pOptionsGroup);
    pLayout->addStretch(1);
    pLayout->addWidget(pButtons);

    resize(560, 0);
    restoreGeometry(QSettings().value("geometry").toByteArray());

    connect(m_pLocalBranch, &QComboBox::currentTextChanged, this, &CPushDialog::OnLocalBranchChanged);
    connect(m_pRemote, &QComboBox::currentIndexChanged, this, &CPushDialog::FillRemoteBranches);
    connect(m_pUrlMode, &QRadioButton::toggled, this, &CPushDialog::FillRemoteBranches);
    // As in TortoiseGit, "Set upstream" and the two "Always push" options exclude each other.
    connect(m_pSetUpstream, &QCheckBox::toggled, this, [this](bool bChecked)
    {
        if ( bChecked )
        {
            m_pSetPushRemote->setChecked(false);
            m_pSetPushBranch->setChecked(false);
        }
    });
    for (QCheckBox *pBox : {m_pSetPushRemote, m_pSetPushBranch})
    {
        connect(pBox, &QCheckBox::toggled, this, [this](bool bChecked)
        {
            if ( bChecked )
            {
                m_pSetUpstream->setChecked(false);
            }
        });
    }
    for (QCheckBox *pBox : {m_pPushAll, m_pForceWithLease, m_pForce, m_pTags, m_pSetUpstream, m_pSetPushRemote, m_pSetPushBranch})
    {
        connect(pBox, &QCheckBox::toggled, this, &CPushDialog::UpdateEnabled);
    }
    connect(m_pUrlMode, &QRadioButton::toggled, this, &CPushDialog::UpdateEnabled);
    connect(m_pRemote, &QComboBox::currentIndexChanged, this, &CPushDialog::UpdateEnabled);
    connect(pManage, &QPushButton::clicked, this, [this]
    {
        CRemotesDialog remotesDialog(m_sTop, m_pRemote->currentText(), *this);
        remotesDialog.exec();
        FillRemotes(m_pRemote->currentText());
    });
    connect(pButtons, &QDialogButtonBox::accepted, this, &CPushDialog::Push);
    connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    FillRemoteBranches();
    OnLocalBranchChanged(m_pLocalBranch->currentText());
}

CPushDialog::~CPushDialog()
{
    QSettings().setValue("geometry", saveGeometry());
}

QString CPushDialog::Config(const QString &sKey) const
{
    return git_util::Text(m_sTop, {"config", "--get", sKey});
}

// The list of "Remote" in "Destination". sSelect: the remote that is selected, when it is in the list.
void CPushDialog::FillRemotes(const QString &sSelect)
{
    m_pRemote->clear();
    const QStringList remotes = git_util::Lines(m_sTop, {"remote"});
    // As in TortoiseGit, a repository with more than one remote can push to all of them.
    if ( remotes.size() > 1 )
    {
        m_pRemote->addItem(tr("- All remotes -"), remotes);
    }
    for (const QString &sRemote : remotes)
    {
        m_pRemote->addItem(sRemote, QStringList{sRemote});
    }
    // As in TortoiseGit: the single remote, else sSelect, else no remote when there is a choice.
    m_pRemote->setCurrentIndex(remotes.size() == 1 ? 0 : m_pRemote->findText(sSelect));
}

// The remotes of the push. An arbitrary URL is not a remote.
QStringList CPushDialog::SelectedRemotes() const
{
    if ( m_pUrlMode->isChecked() )
    {
        return {};
    }
    return m_pRemote->currentData().toStringList();
}

// As in TortoiseGit, the remote, the remote branch and the options follow the local branch.
void CPushDialog::OnLocalBranchChanged(const QString &sBranch)
{
    const QString sKey = QStringLiteral("branch.") + sBranch;
    // The order in which git looks for the remote of a push.
    for (const QString &sRemoteKey : {sKey + ".pushRemote", QStringLiteral("remote.pushDefault"), sKey + ".remote"})
    {
        const int nIndex = m_pRemote->findText(Config(sRemoteKey));
        if ( nIndex >= 0 )
        {
            m_pRemote->setCurrentIndex(nIndex);
            break;
        }
    }

    // TortoiseGit keeps "Always push to the selected remote branch" in branch.<name>.pushbranch.
    QString sRemoteBranch = Config(sKey + ".pushbranch");
    const QString sUpstream = git_util::UpstreamBranch(m_sTop, sBranch);
    if ( sRemoteBranch.isEmpty() )
    {
        sRemoteBranch = sUpstream.isEmpty() ? sBranch : sUpstream;
    }
    m_pRemoteBranch->setCurrentText(sRemoteBranch);

    m_pSetPushRemote->setChecked(!Config(sKey + ".pushRemote").isEmpty());
    m_pSetPushBranch->setChecked(!Config(sKey + ".pushbranch").isEmpty());
    // As in TortoiseGit: a branch without an upstream gets one with this push. git gives an upstream only to a branch, not to a tag.
    m_pSetUpstream->setChecked(sUpstream.isEmpty() && !sBranch.startsWith(QLatin1String("refs/tags/")));
    UpdateEnabled();
}

// The list of "Remote" in "Ref" has the branches of the selected remote.
void CPushDialog::FillRemoteBranches()
{
    const QString sText = m_pRemoteBranch->currentText();
    m_pRemoteBranch->clear();
    const QStringList remotes = SelectedRemotes();
    if ( remotes.size() == 1 )
    {
        m_pRemoteBranch->addItems(git_util::RemoteBranches(m_sTop, remotes.first()));
    }
    m_pRemoteBranch->setCurrentText(sText);
}

// As in TortoiseGit, each option is off where git does not accept it together with the other options.
void CPushDialog::UpdateEnabled()
{
    const bool bPushAll = m_pPushAll->isChecked();
    const bool bUrl = m_pUrlMode->isChecked();
    const bool bBranch = !bPushAll && m_pLocalBranch->currentText() != QLatin1String(DETACHED_HEAD);
    m_pLocalBranch->setEnabled(!bPushAll);
    m_pRemoteBranch->setEnabled(!bPushAll);
    m_pRemote->setEnabled(!bUrl);
    m_pUrl->setEnabled(bUrl);
    m_pForce->setEnabled(!m_pForceWithLease->isChecked());
    m_pTags->setEnabled(!m_pForceWithLease->isChecked());
    m_pForceWithLease->setEnabled(!m_pForce->isChecked() && !m_pTags->isChecked());
    // A detached HEAD has no branch that can get an upstream.
    m_pSetUpstream->setEnabled(bPushAll || bBranch);
    m_pSetPushRemote->setEnabled(bBranch && SelectedRemotes().size() == 1);
    m_pSetPushBranch->setEnabled(bBranch);
}

void CPushDialog::Push()
{
    const QStringList remotes = SelectedRemotes();
    const QString sUrl = m_pUrl->text().trimmed();
    const QStringList targets = m_pUrlMode->isChecked() ? QStringList{sUrl} : remotes;
    if ( targets.isEmpty() || targets.first().isEmpty() )
    {
        QMessageBox::warning(this, tr("Push"), tr("Please select a remote or enter a URL."));
        return;
    }
    const bool bPushAll = m_pPushAll->isChecked();
    if ( bPushAll && QMessageBox::question(this, tr("Push"), tr("Do you want to push all local branches?"), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes )
    {
        return;
    }

    QList<QStringList> commands;
    const QString sLocal = m_pLocalBranch->currentText();
    const QString sRemoteBranch = m_pRemoteBranch->currentText().trimmed();
    // A disabled "Always push" option keeps the configuration of the branch as it is.
    const QString sKey = QStringLiteral("branch.") + sLocal;
    if ( m_pSetPushRemote->isEnabled() )
    {
        git_util::AddConfigCommand(commands, m_sTop, sKey + ".pushRemote", m_pSetPushRemote->isChecked() ? remotes.first() : QString());
    }
    if ( m_pSetPushBranch->isEnabled() )
    {
        git_util::AddConfigCommand(commands, m_sTop, sKey + ".pushbranch", m_pSetPushBranch->isChecked() ? sRemoteBranch : QString());
    }

    // The order of the options is the order of TortoiseGit.
    QStringList options;
    if ( IsOn(*m_pTags) && !bPushAll )
    {
        options << "--tags";
    }
    if ( IsOn(*m_pForce) )
    {
        options << "--force";
    }
    if ( IsOn(*m_pForceWithLease) )
    {
        options << "--force-with-lease";
    }
    if ( IsOn(*m_pSetUpstream) )
    {
        options << "--set-upstream";
    }
    const QString sRecurse = m_pRecurseSubmodules->currentData().toString();
    if ( sRecurse != m_sConfigRecurse )
    {
        options << QStringLiteral("--recurse-submodules=") + sRecurse;
    }
    const QString sPushOption = m_pPushOption->text().trimmed();
    if ( !sPushOption.isEmpty() )
    {
        options << QStringLiteral("--push-option=") + sPushOption;
    }
    options << "--progress";

    for (const QString &sTarget : targets)
    {
        if ( bPushAll )
        {
            commands << QStringList{"push", "--all"} + options + QStringList{"--", sTarget};
            // git does not accept --all together with --tags: the tags go with a second command.
            if ( IsOn(*m_pTags) )
            {
                commands << QStringList{"push", "--tags"} + options + QStringList{"--", sTarget};
            }
            continue;
        }
        // Without a remote branch, git pushes the local branch to the branch with the same name.
        commands << QStringList{"push"} + options + QStringList{"--", sTarget, sRemoteBranch.isEmpty() ? sLocal : sLocal + QLatin1Char(':') + sRemoteBranch};
    }

    if ( m_pRemoteMode->isChecked() )
    {
        QSettings().setValue(QStringLiteral("lastRemote/") + repository::SettingsKey(m_sTop), m_pRemote->currentText());
    }

    CRunDialog runDialog(m_sTop, commands, *this);
    if ( runDialog.exec() == QDialog::Accepted )
    {
        accept();
    }
}
