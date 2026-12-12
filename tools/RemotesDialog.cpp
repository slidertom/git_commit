#include "RemotesDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include "RunDialog.h"
#include "git_util.h"

// The values of remote.<name>.tagopt for the items of "Tag fetch mode", as in TortoiseGit.
static const char *const TAG_OPTIONS[] = {"", "--no-tags", "--tags"};

CRemotesDialog::CRemotesDialog(const QString &sTop, const QString &sSelect, QWidget &parent)
    : QDialog(&parent)
    , m_sTop(sTop)
{
    setWindowTitle(tr("Manage Remotes"));

    m_pList = new QListWidget;
    m_pList->setMaximumWidth(180);
    m_pName = new QLineEdit;
    m_pUrl = new QLineEdit;
    m_pPushUrl = new QLineEdit;
    m_pPushUrl->setPlaceholderText(tr("the URL"));
    m_pTagOpt = new QComboBox;
    m_pTagOpt->addItems({tr("Reachable (default)"), tr("None"), tr("All")});
    m_pPrune = new QCheckBox(tr("Prune"));
    m_pPrune->setTristate(true);
    m_pPrune->setToolTip(tr("Checked: a fetch removes the remote-tracking branches that the remote does not have. Middle state: the setting of git (fetch.prune)."));
    m_pPushDefault = new QCheckBox(tr("Push default"));
    m_pPushDefault->setToolTip(tr("remote.pushDefault: a push of a branch without its own push remote goes to this remote."));
    m_pAddSave = new QPushButton(tr("Add New/Save"));
    m_pRename = new QPushButton(tr("Rename"));
    m_pRemove = new QPushButton(tr("Remove"));
    for (QPushButton *pButton : {m_pAddSave, m_pRename, m_pRemove})
    {
        pButton->setAutoDefault(false);
    }

    auto *pForm = new QGridLayout;
    pForm->addWidget(new QLabel(tr("Remote:")), 0, 0);
    pForm->addWidget(m_pName, 0, 1);
    pForm->addWidget(new QLabel(tr("URL:")), 1, 0);
    pForm->addWidget(m_pUrl, 1, 1);
    pForm->addWidget(new QLabel(tr("Push URL:")), 2, 0);
    pForm->addWidget(m_pPushUrl, 2, 1);
    pForm->addWidget(new QLabel(tr("Tag fetch mode:")), 3, 0);
    pForm->addWidget(m_pTagOpt, 3, 1, Qt::AlignLeft);
    pForm->addWidget(m_pPrune, 4, 0, 1, 2);
    pForm->addWidget(m_pPushDefault, 5, 0, 1, 2);
    pForm->setColumnStretch(1, 1);
    pForm->setRowStretch(6, 1);
    auto *pFormButtons = new QHBoxLayout;
    pFormButtons->addStretch(1);
    pFormButtons->addWidget(m_pAddSave);
    pFormButtons->addWidget(m_pRename);
    pFormButtons->addWidget(m_pRemove);
    auto *pRight = new QVBoxLayout;
    pRight->addLayout(pForm, 1);
    pRight->addLayout(pFormButtons);
    auto *pTop = new QHBoxLayout;
    pTop->addWidget(m_pList);
    pTop->addLayout(pRight, 1);

    auto *pButtons = new QDialogButtonBox(QDialogButtonBox::Close);
    auto *pLayout = new QVBoxLayout(this);
    pLayout->addLayout(pTop, 1);
    pLayout->addWidget(pButtons);
    resize(640, 320);

    for (QLineEdit *pEdit : {m_pName, m_pUrl, m_pPushUrl})
    {
        connect(pEdit, &QLineEdit::textEdited, this, [this]
        {
            m_bChanged = true;
            UpdateButtons();
        });
    }
    connect(m_pTagOpt, &QComboBox::activated, this, [this] { m_bChanged = true; });
    for (QCheckBox *pBox : {m_pPrune, m_pPushDefault})
    {
        connect(pBox, &QCheckBox::clicked, this, [this] { m_bChanged = true; });
    }
    connect(m_pList, &QListWidget::currentTextChanged, this, &CRemotesDialog::OnRemoteChanged);
    connect(m_pAddSave, &QPushButton::clicked, this, &CRemotesDialog::AddOrSave);
    connect(m_pRename, &QPushButton::clicked, this, &CRemotesDialog::Rename);
    connect(m_pRemove, &QPushButton::clicked, this, &CRemotesDialog::Remove);
    connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    FillList(sSelect);
}

// As in TortoiseGit, changes that are not saved are not lost without a question.
void CRemotesDialog::done(int nResult)
{
    if ( !AskSave() )
    {
        return;
    }
    QDialog::done(nResult);
}

void CRemotesDialog::FillList(const QString &sSelect)
{
    {
        const QSignalBlocker blocker(m_pList);
        m_pList->clear();
        m_pList->addItems(git_util::Lines(m_sTop, {"remote"}));
        const QList<QListWidgetItem *> found = m_pList->findItems(sSelect, Qt::MatchExactly);
        m_pList->setCurrentItem(found.isEmpty() ? m_pList->item(0) : found.first());
    }
    LoadRemote();
}

void CRemotesDialog::OnRemoteChanged()
{
    // "Cancel" keeps the changes: the list goes back to their remote. The click selects its row after this signal,
    // so the list goes back after the click.
    if ( !AskSave() )
    {
        QTimer::singleShot(0, this, [this]
        {
            const QSignalBlocker blocker(m_pList);
            m_pList->setCurrentItem(m_pList->findItems(m_sLoaded, Qt::MatchExactly).first());
        });
        return;
    }
    LoadRemote();
}

// Shows the settings of the selected remote. A repository without remotes has no selection: the fields are empty for a new remote.
void CRemotesDialog::LoadRemote()
{
    const QListWidgetItem *pItem = m_pList->currentItem();
    m_sLoaded = pItem ? pItem->text() : QString();
    const QString sKey = QStringLiteral("remote.") + m_sLoaded;
    const auto config = [this](const QString &sKey) { return git_util::Text(m_sTop, {"config", "--get", sKey}); };
    m_pName->setText(m_sLoaded);
    m_pUrl->setText(m_sLoaded.isEmpty() ? QString() : config(sKey + ".url"));
    m_pPushUrl->setText(m_sLoaded.isEmpty() ? QString() : config(sKey + ".pushurl"));
    const QString sTagOpt = m_sLoaded.isEmpty() ? QString() : config(sKey + ".tagopt");
    m_pTagOpt->setCurrentIndex(sTagOpt == QLatin1String(TAG_OPTIONS[1]) ? 1 : sTagOpt == QLatin1String(TAG_OPTIONS[2]) ? 2 : 0);
    const QString sPrune = m_sLoaded.isEmpty() ? QString() : config(sKey + ".prune");
    m_pPrune->setCheckState(sPrune == QLatin1String("true") ? Qt::Checked : sPrune == QLatin1String("false") ? Qt::Unchecked : Qt::PartiallyChecked);
    m_pPushDefault->setChecked(!m_sLoaded.isEmpty() && config(QStringLiteral("remote.pushDefault")) == m_sLoaded);
    m_bChanged = false;
    UpdateButtons();
}

// The git commands that give the remote sName the settings of the fields.
QList<QStringList> CRemotesDialog::SaveCommands(const QString &sName) const
{
    QList<QStringList> commands;
    const QString sKey = QStringLiteral("remote.") + sName;
    git_util::AddConfigCommand(commands, m_sTop, sKey + ".url", m_pUrl->text().trimmed());
    git_util::AddConfigCommand(commands, m_sTop, sKey + ".pushurl", m_pPushUrl->text().trimmed());
    git_util::AddConfigCommand(commands, m_sTop, sKey + ".tagopt", QString::fromLatin1(TAG_OPTIONS[m_pTagOpt->currentIndex()]));
    const Qt::CheckState nPrune = m_pPrune->checkState();
    git_util::AddConfigCommand(commands, m_sTop, sKey + ".prune",
        nPrune == Qt::PartiallyChecked ? QString() : QString::fromLatin1(nPrune == Qt::Checked ? "true" : "false"));
    // The push default of another remote stays when this remote does not take it.
    const QString sPushDefault = git_util::Text(m_sTop, {"config", "--get", "remote.pushDefault"});
    if ( m_pPushDefault->isChecked() || sPushDefault == sName )
    {
        git_util::AddConfigCommand(commands, m_sTop, QStringLiteral("remote.pushDefault"), m_pPushDefault->isChecked() ? sName : QString());
    }
    return commands;
}

// Runs the commands one after the other and stops at the first error, as the settings page of TortoiseGit.
bool CRemotesDialog::RunCommands(const QList<QStringList> &commands)
{
    for (const QStringList &command : commands)
    {
        const CGitOutput result = git_util::Run(m_sTop, command);
        if ( !result.m_bOk )
        {
            QMessageBox::critical(this, windowTitle(), result.m_sError);
            return false;
        }
    }
    return true;
}

// Gives false when the user keeps the changes in the fields for a further edit.
bool CRemotesDialog::AskSave()
{
    if ( !m_bChanged || m_sLoaded.isEmpty() )
    {
        return true;
    }
    const QMessageBox::StandardButton nAnswer = QMessageBox::question(this, windowTitle(),
        tr("The settings of the remote \"%1\" are changed. Do you want to save them?").arg(m_sLoaded),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if ( nAnswer == QMessageBox::Cancel )
    {
        return false;
    }
    if ( nAnswer == QMessageBox::Save && !RunCommands(SaveCommands(m_sLoaded)) )
    {
        return false;
    }
    m_bChanged = false;
    return true;
}

void CRemotesDialog::AddOrSave()
{
    const QString sName = m_pName->text().trimmed();
    if ( sName.isEmpty() )
    {
        QMessageBox::warning(this, windowTitle(), tr("The remote name is empty."));
        return;
    }
    const QString sUrl = m_pUrl->text().trimmed();
    if ( sUrl.isEmpty() )
    {
        QMessageBox::warning(this, windowTitle(), tr("The URL is empty."));
        return;
    }
    const bool bExists = git_util::Lines(m_sTop, {"remote"}).contains(sName);
    if ( bExists && sName != m_sLoaded && QMessageBox::question(this, windowTitle(),
        tr("The remote \"%1\" exists. Do you want to overwrite its settings?").arg(sName), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes )
    {
        return;
    }

    if ( bExists )
    {
        if ( RunCommands(SaveCommands(sName)) )
        {
            m_bChanged = false;
            FillList(sName);
        }
        return;
    }

    // The other settings need the remote: they are read after "git remote add".
    if ( !RunCommands({{"remote", "add", "--", sName, sUrl}}) || !RunCommands(SaveCommands(sName)) )
    {
        return;
    }
    m_bChanged = false;
    FillList(sName);
    // As in TortoiseGit, a new remote can get its branches at once.
    if ( QMessageBox::question(this, windowTitle(), tr("Do you want to fetch the branches of the new remote \"%1\" now?").arg(sName)) == QMessageBox::Yes )
    {
        CRunDialog runDialog(m_sTop, {{"fetch", "--progress", "--", sName}}, *this);
        runDialog.exec();
    }
}

void CRemotesDialog::Rename()
{
    // "Rename" also saves the other changes of the fields, for the new name.
    const QString sName = m_pName->text().trimmed();
    if ( RunCommands({{"remote", "rename", "--", m_sLoaded, sName}}) && RunCommands(SaveCommands(sName)) )
    {
        m_bChanged = false;
        FillList(sName);
    }
}

void CRemotesDialog::Remove()
{
    if ( QMessageBox::question(this, windowTitle(), tr("Do you want to remove the remote \"%1\"? git also removes its remote-tracking branches.").arg(m_sLoaded),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes )
    {
        return;
    }
    if ( RunCommands({{"remote", "remove", "--", m_sLoaded}}) )
    {
        m_bChanged = false;
        FillList(QString());
    }
}

void CRemotesDialog::UpdateButtons()
{
    const QString sName = m_pName->text().trimmed();
    m_pRename->setEnabled(!m_sLoaded.isEmpty() && !sName.isEmpty() && sName != m_sLoaded);
    m_pRemove->setEnabled(!m_sLoaded.isEmpty());
}
