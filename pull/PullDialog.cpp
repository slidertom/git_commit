#include "PullDialog.h"

#include <algorithm>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

#include "RemotesDialog.h"
#include "RunDialog.h"
#include "git_util.h"
#include "repository.h"
#include "widget_util.h"

using widget_util::IsOn;

// A checkbox with three states, as in TortoiseGit: the middle state keeps the setting of git.
static QCheckBox *NewTriStateBox(const QString &sText, const QString &sToolTip)
{
    auto *pBox = new QCheckBox(sText);
    pBox->setTristate(true);
    pBox->setCheckState(Qt::PartiallyChecked);
    pBox->setToolTip(sToolTip);
    return pBox;
}

CPullDialog::CPullDialog(const QString &sTop, const QString &sTitlePath)
    : m_sTop(sTop)
{
    setWindowTitle(tr("%1 - Pull").arg(sTitlePath));
    QSettings settings;
    const QString sRepoKey = repository::SettingsKey(m_sTop);

    m_pRemoteMode = new QRadioButton(tr("Remote:"));
    m_pRemoteMode->setChecked(true);
    m_pRemote = new QComboBox;
    // As in TortoiseGit, "Manage Remotes" opens the remote settings of the repository.
    auto *pManage = new QLabel(QStringLiteral("<a href=\"manage\">%1</a>").arg(tr("Manage Remotes")));
    m_pUrlMode = new QRadioButton(tr("Arbitrary URL:"));
    m_pUrl = new QLineEdit;
    m_pRemoteBranch = new QComboBox;
    m_pRemoteBranch->setEditable(true);
    auto *pRemoteGroup = new QGroupBox(tr("Remote"));
    auto *pRemoteLayout = new QGridLayout(pRemoteGroup);
    pRemoteLayout->addWidget(m_pRemoteMode, 0, 0);
    pRemoteLayout->addWidget(m_pRemote, 0, 1);
    pRemoteLayout->addWidget(pManage, 0, 2);
    pRemoteLayout->addWidget(m_pUrlMode, 1, 0);
    pRemoteLayout->addWidget(m_pUrl, 1, 1, 1, 2);
    pRemoteLayout->addWidget(new QLabel(tr("Remote Branch:")), 2, 0);
    pRemoteLayout->addWidget(m_pRemoteBranch, 2, 1, 1, 2);
    pRemoteLayout->setColumnStretch(1, 1);

    m_pNoFastForward = new QCheckBox(tr("No Fast Forward"));
    m_pNoFastForward->setToolTip(tr("--no-ff: make a merge commit also when a fast forward is possible."));
    m_pFastForwardOnly = new QCheckBox(tr("Fast Forward Only"));
    m_pFastForwardOnly->setToolTip(tr("--ff-only: stop when the pull needs a merge commit."));
    m_pFastForwardOnly->setChecked(settings.value(QStringLiteral("ffOnly/") + sRepoKey).toBool());
    m_pSquash = new QCheckBox(tr("Squash"));
    m_pSquash->setToolTip(tr("--squash: put the changes into the work tree and the index, without a commit and without a merge."));
    m_pNoCommit = new QCheckBox(tr("No Commit"));
    m_pNoCommit->setToolTip(tr("--no-commit: merge, but stop before the merge commit."));
    m_pRebase = new QCheckBox(tr("Rebase"));
    m_pRebase->setToolTip(tr("--rebase: put the local commits on top of the remote branch, in place of a merge."));
    m_pTags = NewTriStateBox(tr("Tags"), tr("Checked: --tags, all tags. Clear: --no-tags. Middle state: the setting of git (remote.<name>.tagopt)."));
    m_pPrune = NewTriStateBox(tr("Prune"), tr("Checked: --prune, remove the remote-tracking branches that the remote does not have. Clear: --no-prune. Middle state: the setting of git (fetch.prune)."));
    m_pDepth = new QCheckBox(tr("Depth"));
    m_pDepthValue = new QSpinBox;
    m_pDepthValue->setRange(1, 1000000);
    // As in TortoiseGit, only a shallow clone has the depth option.
    const bool bShallow = git_util::Text(m_sTop, {"rev-parse", "--is-shallow-repository"}) == QLatin1String("true");
    m_pDepth->setVisible(bShallow);
    m_pDepth->setEnabled(bShallow);
    m_pDepthValue->setVisible(bShallow);
    auto *pDepthRow = new QHBoxLayout;
    pDepthRow->addWidget(m_pDepth);
    pDepthRow->addWidget(m_pDepthValue);
    pDepthRow->addStretch(1);
    auto *pOptionsGroup = new QGroupBox(tr("Options"));
    auto *pOptionsLayout = new QGridLayout(pOptionsGroup);
    pOptionsLayout->addWidget(m_pNoFastForward, 0, 0);
    pOptionsLayout->addWidget(m_pFastForwardOnly, 0, 1);
    pOptionsLayout->addWidget(m_pSquash, 1, 0);
    pOptionsLayout->addWidget(m_pNoCommit, 1, 1);
    pOptionsLayout->addWidget(m_pRebase, 2, 0);
    pOptionsLayout->addWidget(m_pTags, 3, 0);
    pOptionsLayout->addWidget(m_pPrune, 3, 1);
    pOptionsLayout->addLayout(pDepthRow, 4, 0, 1, 2);

    auto *pButtons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    auto *pLayout = new QVBoxLayout(this);
    pLayout->addWidget(pRemoteGroup);
    pLayout->addWidget(pOptionsGroup);
    pLayout->addStretch(1);
    pLayout->addWidget(pButtons);

    // As in TortoiseGit: the upstream of the current branch, else the remote of the last pull and the branch with the same name.
    const QString sBranch = git_util::Text(m_sTop, {"branch", "--show-current"});
    const QString sUpstream = git_util::UpstreamBranch(m_sTop, sBranch);
    const QString sUpstreamRemote = git_util::Text(m_sTop, {"config", "--get", "branch." + sBranch + ".remote"});
    FillRemotes(git_util::Lines(m_sTop, {"remote"}).contains(sUpstreamRemote) ? sUpstreamRemote : settings.value(QStringLiteral("lastRemote/") + sRepoKey).toString());
    FillRemoteBranches();
    m_pRemoteBranch->setCurrentText(sUpstream.isEmpty() ? sBranch : sUpstream);

    // The branch setting of git comes before the setting for all branches.
    QString sRebase = git_util::Text(m_sTop, {"config", "--get", "branch." + sBranch + ".rebase"});
    if ( sRebase.isEmpty() )
    {
        sRebase = git_util::Text(m_sTop, {"config", "--get", "pull.rebase"});
    }
    m_pRebase->setChecked(!sRebase.isEmpty() && sRebase != QLatin1String("false"));

    resize(520, 0);
    restoreGeometry(settings.value("geometry").toByteArray());

    connect(m_pRemote, &QComboBox::currentIndexChanged, this, &CPullDialog::FillRemoteBranches);
    connect(m_pUrlMode, &QRadioButton::toggled, this, &CPullDialog::FillRemoteBranches);
    connect(m_pUrlMode, &QRadioButton::toggled, this, &CPullDialog::UpdateEnabled);
    for (QCheckBox *pBox : {m_pNoFastForward, m_pFastForwardOnly, m_pRebase, m_pDepth})
    {
        connect(pBox, &QCheckBox::toggled, this, &CPullDialog::UpdateEnabled);
    }
    connect(pManage, &QLabel::linkActivated, this, [this]
    {
        CRemotesDialog remotesDialog(m_sTop, m_pRemote->currentText(), *this);
        remotesDialog.exec();
        FillRemotes(m_pRemote->currentText());
    });
    connect(pButtons, &QDialogButtonBox::accepted, this, &CPullDialog::Pull);
    connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    UpdateEnabled();
}

CPullDialog::~CPullDialog()
{
    QSettings().setValue("geometry", saveGeometry());
}

// The list of "Remote": sSelect is selected when it is in the list, else the first remote.
void CPullDialog::FillRemotes(const QString &sSelect)
{
    m_pRemote->clear();
    m_pRemote->addItems(git_util::Lines(m_sTop, {"remote"}));
    m_pRemote->setCurrentIndex(std::max(0, m_pRemote->findText(sSelect)));
}

// The list of "Remote Branch" has the branches of the selected remote. An arbitrary URL has no known branches.
void CPullDialog::FillRemoteBranches()
{
    const QString sText = m_pRemoteBranch->currentText();
    m_pRemoteBranch->clear();
    if ( m_pRemoteMode->isChecked() )
    {
        m_pRemoteBranch->addItems(git_util::RemoteBranches(m_sTop, m_pRemote->currentText()));
    }
    m_pRemoteBranch->setCurrentText(sText);
}

// As in TortoiseGit, each option is off where git does not accept it together with the other options.
void CPullDialog::UpdateEnabled()
{
    const bool bUrl = m_pUrlMode->isChecked();
    m_pRemote->setEnabled(!bUrl);
    m_pUrl->setEnabled(bUrl);
    // TortoiseGit does not rebase onto an arbitrary URL.
    m_pRebase->setEnabled(!bUrl);
    // A rebase makes no merge, so the merge options are off.
    const bool bMerge = !IsOn(*m_pRebase);
    m_pNoFastForward->setEnabled(bMerge && !m_pFastForwardOnly->isChecked());
    m_pFastForwardOnly->setEnabled(bMerge && !m_pNoFastForward->isChecked());
    m_pSquash->setEnabled(bMerge);
    m_pNoCommit->setEnabled(bMerge);
    m_pDepthValue->setEnabled(IsOn(*m_pDepth));
}

void CPullDialog::Pull()
{
    const QString sTarget = m_pUrlMode->isChecked() ? m_pUrl->text().trimmed() : m_pRemote->currentText();
    if ( sTarget.isEmpty() )
    {
        QMessageBox::warning(this, tr("Pull"), tr("Please select a remote or enter a URL."));
        return;
    }
    const QString sRemoteBranch = m_pRemoteBranch->currentText().trimmed();
    if ( IsOn(*m_pRebase) && sRemoteBranch.isEmpty() )
    {
        QMessageBox::warning(this, tr("Pull"), tr("A rebase needs a remote branch."));
        return;
    }

    // The order of the options is the order of TortoiseGit.
    QStringList args {"pull", "--progress", "-v", IsOn(*m_pRebase) ? "--rebase" : "--no-rebase"};
    if ( m_pTags->checkState() != Qt::PartiallyChecked )
    {
        args << (m_pTags->checkState() == Qt::Checked ? "--tags" : "--no-tags");
    }
    if ( IsOn(*m_pNoFastForward) )
    {
        args << "--no-ff";
    }
    if ( IsOn(*m_pFastForwardOnly) )
    {
        args << "--ff-only";
    }
    if ( IsOn(*m_pSquash) )
    {
        args << "--squash";
    }
    if ( IsOn(*m_pNoCommit) )
    {
        args << "--no-commit";
    }
    if ( IsOn(*m_pDepth) )
    {
        args << "--depth" << QString::number(m_pDepthValue->value());
    }
    if ( m_pPrune->checkState() != Qt::PartiallyChecked )
    {
        args << (m_pPrune->checkState() == Qt::Checked ? "--prune" : "--no-prune");
    }
    args << "--" << sTarget;
    // Without a remote branch, git pulls the upstream branch of the current branch.
    if ( !sRemoteBranch.isEmpty() )
    {
        args << sRemoteBranch;
    }

    QSettings settings;
    const QString sRepoKey = repository::SettingsKey(m_sTop);
    if ( m_pRemoteMode->isChecked() )
    {
        settings.setValue(QStringLiteral("lastRemote/") + sRepoKey, sTarget);
    }
    settings.setValue(QStringLiteral("ffOnly/") + sRepoKey, m_pFastForwardOnly->isChecked());

    CRunDialog runDialog(m_sTop, {args}, *this);
    if ( runDialog.exec() == QDialog::Accepted )
    {
        accept();
    }
}
