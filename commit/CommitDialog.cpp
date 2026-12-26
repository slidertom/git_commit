#include "CommitDialog.h"

#include <QAction>
#include <QCheckBox>
#include <QDateTimeEdit>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QTemporaryFile>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include "MessageEdit.h"
#include "RunDialog.h"
#include "diff_dialog.h"
#include "diff_window.h"
#include "file_status.h"
#include "git_util.h"
#include "recent_messages.h"

// Columns of the file list.
enum
{
    COL_PATH,
    COL_EXTENSION,
    COL_STATUS,
    COL_LINES_ADDED,
    COL_LINES_REMOVED
};

// Data of a list item, in COL_PATH.
static const int ROLE_STATUS = Qt::UserRole;         // EFileStatus
static const int ROLE_GIT_PATHS = Qt::UserRole + 1;  // CStatusEntry::m_gitPaths

static EFileStatus ItemStatus(const QTreeWidgetItem &item)
{
    return EFileStatus(item.data(COL_PATH, ROLE_STATUS).toInt());
}

static QStringList ItemGitPaths(const QTreeWidgetItem &item)
{
    return item.data(COL_PATH, ROLE_GIT_PATHS).toStringList();
}

// true if a "Check:" link is for the files of this status
static bool LinkMatches(const QString &sLink, EFileStatus nStatus)
{
    if ( sLink == QLatin1String("unversioned") )
    {
        return nStatus == EFileStatus::Unversioned;
    }
    if ( sLink == QLatin1String("versioned") )
    {
        return nStatus != EFileStatus::Unversioned;
    }
    if ( sLink == QLatin1String("added") )
    {
        return nStatus == EFileStatus::Added;
    }
    if ( sLink == QLatin1String("deleted") )
    {
        return nStatus == EFileStatus::Deleted;
    }
    if ( sLink == QLatin1String("modified") )
    {
        return nStatus == EFileStatus::Modified;
    }
    return true; // "all" and "none"
}

namespace
{
// The file list: a click on a check box does not change the selection, as in TortoiseGit.
class CFileList final : public QTreeWidget
{
// Operations
protected:
    QItemSelectionModel::SelectionFlags selectionCommand(const QModelIndex &index, const QEvent *pEvent) const override
    {
        // Without this, the release of a click on the check box of a selected row selects only that row.
        // QAbstractItemView::setCurrentIndex() gives no event.
        if ( pEvent && pEvent->type() == QEvent::MouseButtonRelease
            && IsOnCheckBox(index, static_cast<const QMouseEvent &>(*pEvent).position().toPoint()) )
        {
            return QItemSelectionModel::NoUpdate;
        }
        return QTreeWidget::selectionCommand(index, pEvent);
    }

private:
    // The same check box area as QStyledItemDelegate::editorEvent(), which changes the check mark.
    bool IsOnCheckBox(const QModelIndex &index, const QPoint &pos) const
    {
        if ( index.column() != COL_PATH )
        {
            return false;
        }
        QStyleOptionViewItem option;
        initViewItemOption(&option);
        option.rect = visualRect(index);
        option.features |= QStyleOptionViewItem::HasCheckIndicator;
        return style()->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &option, this).contains(pos);
    }
};
}

// Writes the data of a git command to a temporary file. The file is deleted together with the object.
static void WriteFile(QTemporaryFile &file, const QByteArray &data)
{
    file.open();
    file.write(data);
    file.close();
}

// The git options that give the paths in a file, with \0 between them: the number of paths has no limit.
static QStringList PathspecFile(QTemporaryFile &file, const QStringList &paths)
{
    WriteFile(file, paths.join(QChar(u'\0')).toUtf8());
    return {QStringLiteral("--pathspec-from-file=") + file.fileName(), QStringLiteral("--pathspec-file-nul")};
}

CCommitDialog::CCommitDialog(const QString &sTop, const QStringList &paths, const QString &sTitlePath)
    : m_sTop(sTop)
    , m_paths(paths)
{
    setWindowTitle(tr("%1 - Commit").arg(sTitlePath));
    setWindowFlags(windowFlags() | Qt::WindowMinMaxButtonsHint);

    m_pBranchName = new QLabel;
    m_pBranchName->setTextFormat(Qt::PlainText);
    QFont branchFont = m_pBranchName->font();
    branchFont.setBold(true);
    m_pBranchName->setFont(branchFont);
    UpdateBranch();
    m_pNewBranchName = new QLineEdit;
    m_pNewBranchName->hide();
    m_pNewBranch = new QCheckBox(tr("new branch"));
    // As in TortoiseGit: no new branch while a merge is not complete.
    m_pNewBranch->setEnabled(!git_util::Run(m_sTop, {"rev-parse", "-q", "--verify", "MERGE_HEAD"}).m_bOk);
    auto *pBranchRow = new QHBoxLayout;
    pBranchRow->addWidget(new QLabel(tr("Commit to:")));
    pBranchRow->addWidget(m_pBranchName);
    pBranchRow->addWidget(m_pNewBranchName, 1);
    pBranchRow->addWidget(m_pNewBranch);
    pBranchRow->addStretch(1);

    m_pMessage = new CMessageEdit;
    m_pAmend = new QCheckBox(tr("Amend Last Commit"));
    auto *pSignOff = new QPushButton(tr("Add Signed-off-by"));
    // Without this, Enter in the file list is a click on this button.
    pSignOff->setAutoDefault(false);
    // As in TortoiseGit, the two fields are for use only when their checkbox is set.
    m_pSetAuthorDate = new QCheckBox(tr("Set author date"));
    m_pAuthorDate = new QDateTimeEdit(QDateTime::currentDateTime());
    m_pAuthorDate->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    m_pAuthorDate->setCalendarPopup(true);
    m_pAuthorDate->setEnabled(false);
    m_pSetAuthor = new QCheckBox(tr("Set author"));
    // git prints the author of a new commit as "Name <e-mail> <time>": the field starts with "Name <e-mail>".
    const QString sIdent = git_util::Text(m_sTop, {"var", "GIT_AUTHOR_IDENT"});
    m_pAuthor = new QLineEdit(sIdent.left(sIdent.indexOf(QLatin1Char('>')) + 1));
    m_pAuthor->setEnabled(false);
    auto *pMessageGroup = new QGroupBox(tr("Message:"));
    auto *pMessageLayout = new QGridLayout(pMessageGroup);
    pMessageLayout->addWidget(m_pMessage, 0, 0, 1, 2);
    pMessageLayout->addWidget(m_pAmend, 1, 0);
    pMessageLayout->addWidget(pSignOff, 1, 1, Qt::AlignRight);
    pMessageLayout->addWidget(m_pSetAuthorDate, 2, 0);
    pMessageLayout->addWidget(m_pAuthorDate, 2, 1, Qt::AlignLeft);
    pMessageLayout->addWidget(m_pSetAuthor, 3, 0);
    pMessageLayout->addWidget(m_pAuthor, 3, 1);
    pMessageLayout->setColumnStretch(1, 1);

    auto *pCheckLinks = new QLabel(tr("Check: <a href=\"all\">All</a> &nbsp; <a href=\"none\">None</a> &nbsp; "
        "<a href=\"unversioned\">Unversioned</a> &nbsp; <a href=\"versioned\">Versioned</a> &nbsp; "
        "<a href=\"added\">Added</a> &nbsp; <a href=\"deleted\">Deleted</a> &nbsp; <a href=\"modified\">Modified</a>"));
    m_pFileList = new CFileList;
    m_pFileList->setHeaderLabels({tr("Path"), tr("Extension"), tr("Status"), tr("Lines added"), tr("Lines removed")});
    m_pFileList->setRootIsDecorated(false);
    m_pFileList->setUniformRowHeights(true);
    m_pFileList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_pFileList->setContextMenuPolicy(Qt::CustomContextMenu);
    m_pFileList->header()->setStretchLastSection(false);
    m_pFileList->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_pFileList->header()->setSectionResizeMode(COL_PATH, QHeaderView::Stretch);
    m_pFileList->sortByColumn(COL_PATH, Qt::AscendingOrder);
    m_pShowUnversioned = new QCheckBox(tr("Show Unversioned Files"));
    m_pShowUnversioned->setChecked(QSettings().value("showUnversioned", true).toBool());
    m_pWholeProject = new QCheckBox(tr("Show Whole Project"));
    m_pCountLabel = new QLabel;
    auto *pFilesGroup = new QGroupBox(tr("Changes made (double-click on file for diff):"));
    auto *pFilesLayout = new QGridLayout(pFilesGroup);
    pFilesLayout->addWidget(pCheckLinks, 0, 0, 1, 2);
    pFilesLayout->addWidget(m_pFileList, 1, 0, 1, 2);
    pFilesLayout->addWidget(m_pShowUnversioned, 2, 0);
    pFilesLayout->addWidget(m_pCountLabel, 2, 1, Qt::AlignRight);
    pFilesLayout->addWidget(m_pWholeProject, 3, 0);

    auto *pSplitter = new QSplitter(Qt::Vertical);
    pSplitter->addWidget(pMessageGroup);
    pSplitter->addWidget(pFilesGroup);
    pSplitter->setChildrenCollapsible(false);
    pSplitter->setStretchFactor(1, 1);
    pSplitter->setSizes({260, 400});

    // "Commit" with a menu for the other two commit commands, as in TortoiseGit.
    auto *pCommit = new QAction(tr("Commit"), this);
    auto *pCommitMenu = new QMenu(this);
    pCommitMenu->addAction(tr("ReCommit"), this, [this] { Commit(true, false); });
    pCommitMenu->addAction(tr("Commit && push"), this, [this] { Commit(false, true); });
    m_pCommitButton = new QToolButton;
    m_pCommitButton->setDefaultAction(pCommit);
    m_pCommitButton->setMenu(pCommitMenu);
    m_pCommitButton->setPopupMode(QToolButton::MenuButtonPopup);
    auto *pCancel = new QPushButton(tr("Cancel"));
    // Without this, Enter in the file list is a click on "Cancel".
    pCancel->setAutoDefault(false);
    auto *pButtons = new QHBoxLayout;
    pButtons->addStretch();
    pButtons->addWidget(m_pCommitButton);
    pButtons->addWidget(pCancel);

    auto *pLayout = new QVBoxLayout(this);
    pLayout->addLayout(pBranchRow);
    pLayout->addWidget(pSplitter, 1);
    pLayout->addLayout(pButtons);

    resize(820, 680);
    restoreGeometry(QSettings().value("geometry").toByteArray());

    connect(&m_statusProc, &QProcess::finished, this, &CCommitDialog::OnStatusFinished);
    connect(&m_numstatProc, &QProcess::finished, this, &CCommitDialog::OnNumstatFinished);
    connect(m_pNewBranch, &QCheckBox::toggled, this, &CCommitDialog::OnNewBranchToggled);
    connect(m_pAmend, &QCheckBox::toggled, this, &CCommitDialog::OnAmendToggled);
    connect(pSignOff, &QPushButton::clicked, this, &CCommitDialog::OnSignOff);
    connect(m_pMessage, &CMessageEdit::ContextMenuOpens, this, &CCommitDialog::OnMessageMenu);
    connect(m_pSetAuthorDate, &QCheckBox::toggled, m_pAuthorDate, &QWidget::setEnabled);
    connect(m_pSetAuthor, &QCheckBox::toggled, m_pAuthor, &QWidget::setEnabled);
    connect(pCheckLinks, &QLabel::linkActivated, this, &CCommitDialog::OnCheckLink);
    connect(m_pFileList, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *pItem) { OnItemChanged(*pItem); });
    connect(m_pFileList, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *pItem) { CompareWithBase(*pItem); });
    connect(m_pFileList, &QTreeWidget::customContextMenuRequested, this, &CCommitDialog::OnContextMenu);
    connect(m_pShowUnversioned, &QCheckBox::toggled, this, &CCommitDialog::LoadStatus);
    connect(m_pWholeProject, &QCheckBox::toggled, this, &CCommitDialog::LoadStatus);
    connect(pCommit, &QAction::triggered, this, [this] { Commit(false, false); });
    connect(pCancel, &QPushButton::clicked, this, &QDialog::reject);
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), this, m_pCommitButton, &QToolButton::click);
    // F5 reads the changes again, as in TortoiseGit: for example after a commit with another program. Not while git status runs.
    new QShortcut(QKeySequence(Qt::Key_F5), this, this, [this]
    {
        if ( m_statusProc.state() == QProcess::NotRunning )
        {
            LoadStatus();
        }
    });

    m_pMessage->setFocus();
    LoadStatus();
}

CCommitDialog::~CCommitDialog()
{
    QSettings settings;
    settings.setValue("geometry", saveGeometry());
    settings.setValue("showUnversioned", m_pShowUnversioned->isChecked());
}

// The path arguments of the git commands for the list: the paths of the dialog, or none for the full repository.
QStringList CCommitDialog::PathArgs() const
{
    if ( m_pWholeProject->isChecked() )
    {
        return {};
    }
    return QStringList{QStringLiteral("--")} + m_paths;
}

// While "git status" runs, the controls that start it again or that use its result are off.
void CCommitDialog::SetBusy(bool bBusy)
{
    m_pShowUnversioned->setEnabled(!bBusy);
    m_pWholeProject->setEnabled(!bBusy);
    m_pCommitButton->setEnabled(!bBusy);
}

void CCommitDialog::LoadStatus()
{
    // The line counts of the old list are of no use for the new list.
    if ( m_numstatProc.state() != QProcess::NotRunning )
    {
        m_numstatProc.kill();
        m_numstatProc.waitForFinished();
    }

    // The check marks stay after a new load, as in TortoiseGit (m_mapFilenameToChecked of its file list).
    for (int i = 0; i < m_pFileList->topLevelItemCount(); ++i)
    {
        const QTreeWidgetItem &item = *m_pFileList->topLevelItem(i);
        m_checked[item.text(COL_PATH)] = item.checkState(COL_PATH);
    }
    m_pFileList->clear();
    m_pCountLabel->setText(tr("Please wait: git reads the changes..."));
    SetBusy(true);
    const QString sUntracked = m_pShowUnversioned->isChecked() ? QStringLiteral("--untracked-files=all") : QStringLiteral("--untracked-files=no");
    git_util::Start(m_statusProc, m_sTop, QStringList{"status", "--porcelain=v2", "-z", sUntracked} + PathArgs());
}

void CCommitDialog::OnStatusFinished(int nExitCode)
{
    SetBusy(false);
    if ( nExitCode != 0 )
    {
        m_pCountLabel->setText(QString::fromUtf8(m_statusProc.readAllStandardError()).trimmed());
        return;
    }

    const QList<CStatusEntry> entries = git_util::ParseStatus(m_statusProc.readAllStandardOutput());
    QStringList words;
    {
        const QSignalBlocker blocker(m_pFileList);
        m_pFileList->setSortingEnabled(false);
        for (const CStatusEntry &entry : entries)
        {
            const QFileInfo fileInfo(entry.m_sPath);
            const QString sExtension = fileInfo.suffix();
            words << entry.m_sPath << fileInfo.fileName() << fileInfo.completeBaseName();
            auto *pItem = new QTreeWidgetItem(m_pFileList);
            pItem->setText(COL_PATH, entry.m_sPath);
            pItem->setText(COL_EXTENSION, sExtension.isEmpty() ? sExtension : QLatin1Char('.') + sExtension);
            pItem->setText(COL_STATUS, file_status::Text(entry.m_nStatus));
            pItem->setData(COL_PATH, ROLE_STATUS, int(entry.m_nStatus));
            pItem->setData(COL_PATH, ROLE_GIT_PATHS, entry.m_gitPaths);
            // As in TortoiseGit, an unversioned file is not in the commit until the user sets its checkbox.
            const Qt::CheckState nDefault = entry.m_nStatus == EFileStatus::Unversioned ? Qt::Unchecked : Qt::Checked;
            pItem->setCheckState(COL_PATH, m_checked.value(entry.m_sPath, nDefault));
            for (int nCol = COL_PATH; nCol <= COL_LINES_REMOVED; ++nCol)
            {
                pItem->setForeground(nCol, file_status::Brush(entry.m_nStatus));
            }
        }
        m_pFileList->setSortingEnabled(true);
    }
    UpdateCount();

    // The message field proposes the path of each file, its name, and its name without the extension.
    // A file name that starts with a dot and has no other dot (.gitignore) has an empty name without the extension.
    words.removeAll(QString());
    words.removeDuplicates();
    words.sort(Qt::CaseInsensitive);
    m_pMessage->SetWords(words);

    git_util::Start(m_numstatProc, m_sTop, QStringList{"diff", "--numstat", "-z", "HEAD"} + PathArgs());
}

void CCommitDialog::OnNumstatFinished(int /*nExitCode*/, QProcess::ExitStatus nExitStatus)
{
    // LoadStatus() stopped the command: its output is for the old list.
    if ( nExitStatus != QProcess::NormalExit )
    {
        return;
    }

    const QHash<QString, CLineCount> counts = git_util::ParseNumstat(m_numstatProc.readAllStandardOutput());
    const QSignalBlocker blocker(m_pFileList);
    for (int i = 0; i < m_pFileList->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *pItem = m_pFileList->topLevelItem(i);
        const auto itCount = counts.constFind(pItem->text(COL_PATH));
        // An unversioned file has no line counts.
        if ( itCount == counts.constEnd() )
        {
            continue;
        }
        pItem->setData(COL_LINES_ADDED, Qt::DisplayRole, itCount->m_added);
        pItem->setData(COL_LINES_REMOVED, Qt::DisplayRole, itCount->m_removed);
    }
}

// Shows the current branch after "Commit to:" and gives its name. A detached HEAD has no branch name.
QString CCommitDialog::UpdateBranch()
{
    const QString sBranch = git_util::Text(m_sTop, {"branch", "--show-current"});
    m_pBranchName->setText(sBranch.isEmpty() ? tr("(no branch)") : sBranch);
    return sBranch;
}

// As in TortoiseGit, the name field of the new branch takes the place of the current branch name.
void CCommitDialog::OnNewBranchToggled(bool bChecked)
{
    m_pBranchName->setVisible(!bChecked);
    m_pNewBranchName->setVisible(bChecked);
    if ( bChecked )
    {
        m_pNewBranchName->setFocus();
    }
}

void CCommitDialog::OnAmendToggled(bool bChecked)
{
    if ( !bChecked )
    {
        m_pMessage->setPlainText(m_sSavedMessage);
        return;
    }
    m_sSavedMessage = m_pMessage->toPlainText();
    m_pMessage->setPlainText(git_util::Text(m_sTop, {"log", "-1", "--format=%B"}));
}

// Adds the "Signed-off-by" line of the user to the message, with the rules of TortoiseGit.
void CCommitDialog::OnSignOff()
{
    // git prints the committer as "Name <e-mail> <time>".
    const QString sIdent = git_util::Text(m_sTop, {"var", "GIT_COMMITTER_IDENT"});
    const QString sLine = QStringLiteral("Signed-off-by: ") + sIdent.left(sIdent.indexOf(QLatin1Char('>')) + 1);
    QString sMessage = m_pMessage->toPlainText();
    if ( sMessage.contains(sLine) )
    {
        return;
    }

    // An empty line comes before the new line, unless the last line of the message is a "-by: " line too.
    sMessage.remove(QRegularExpression(QStringLiteral("\\s+$")));
    const qsizetype nLastNewline = sMessage.lastIndexOf(QLatin1Char('\n'));
    const bool bAfterByLine = nLastNewline > 0 && sMessage.indexOf(QLatin1String("-by: "), nLastNewline) != -1;
    m_pMessage->setPlainText(sMessage + QLatin1String(bAfterByLine ? "\n" : "\n\n") + sLine + QLatin1Char('\n'));
}

// As in TortoiseGit, the menu of the message field has the two paste commands when the repository has recent messages.
void CCommitDialog::OnMessageMenu(QMenu &menu)
{
    const QStringList messages = recent_messages::Load(m_sTop);
    if ( messages.isEmpty() )
    {
        return;
    }

    menu.addSeparator();
    menu.addAction(tr("Paste last message"), this, [this, messages] { PasteMessage(messages.first()); });
    menu.addAction(tr("Paste recent message..."), this, [this, messages]
    {
        const std::optional<QString> message = recent_messages::Choose(messages, *this);
        if ( message )
        {
            PasteMessage(*message);
        }
    });
}

// As in TortoiseGit: when the field has text, a new line comes after the pasted message.
void CCommitDialog::PasteMessage(const QString &sMessage)
{
    const bool bEmpty = m_pMessage->toPlainText().isEmpty();
    m_pMessage->insertPlainText(bEmpty ? sMessage : sMessage + QLatin1Char('\n'));
}

// As in TortoiseGit, a message that was not used for a commit stays in the recent messages.
void CCommitDialog::reject()
{
    const QString sMessage = m_pMessage->toPlainText().trimmed();
    if ( !sMessage.isEmpty() )
    {
        recent_messages::Add(m_sTop, sMessage);
    }
    QDialog::reject();
}

void CCommitDialog::OnCheckLink(const QString &sLink)
{
    const Qt::CheckState nState = sLink == QLatin1String("none") ? Qt::Unchecked : Qt::Checked;
    {
        const QSignalBlocker blocker(m_pFileList);
        for (int i = 0; i < m_pFileList->topLevelItemCount(); ++i)
        {
            QTreeWidgetItem *pItem = m_pFileList->topLevelItem(i);
            if ( LinkMatches(sLink, ItemStatus(*pItem)) )
            {
                pItem->setCheckState(COL_PATH, nState);
            }
        }
    }
    UpdateCount();
}

// A new check mark of a selected file goes to all selected files, as in TortoiseGit (CGitStatusListCtrl::OnLvnItemchanged).
// The other changes of the items come with blocked signals: itemChanged is only a check mark of the user.
void CCommitDialog::OnItemChanged(QTreeWidgetItem &item)
{
    if ( item.isSelected() )
    {
        const Qt::CheckState nState = item.checkState(COL_PATH);
        const QSignalBlocker blocker(m_pFileList);
        for (QTreeWidgetItem *pSelected : m_pFileList->selectedItems())
        {
            pSelected->setCheckState(COL_PATH, nState);
        }
    }
    UpdateCount();
}

void CCommitDialog::UpdateCount()
{
    const int nTotal = m_pFileList->topLevelItemCount();
    if ( nTotal == 0 )
    {
        m_pCountLabel->setText(tr("No files were changed or added since the last commit."));
        return;
    }

    int nChecked = 0;
    for (int i = 0; i < nTotal; ++i)
    {
        if ( m_pFileList->topLevelItem(i)->checkState(COL_PATH) == Qt::Checked )
        {
            ++nChecked;
        }
    }
    m_pCountLabel->setText(tr("%1 files selected, %2 files total").arg(nChecked).arg(nTotal));
}

void CCommitDialog::OnContextMenu(const QPoint &pos)
{
    const QList<QTreeWidgetItem *> items = m_pFileList->selectedItems();
    // A click below the last file.
    if ( items.isEmpty() )
    {
        return;
    }

    bool bAllVersioned = true;
    for (const QTreeWidgetItem *pItem : items)
    {
        if ( ItemStatus(*pItem) == EFileStatus::Unversioned )
        {
            bAllVersioned = false;
        }
    }
    QTreeWidgetItem &first = *items.first();

    QMenu menu(this);
    menu.addAction(tr("Compare with base"), this, [this, &first] { CompareWithBase(first); })->setEnabled(items.size() == 1);
    menu.addAction(tr("Show changes as unified diff"), this, [this, &items] { ShowUnifiedDiff(items); });
    menu.addAction(tr("Revert..."), this, [this, &items] { Revert(items); })->setEnabled(bAllVersioned);
    menu.addSeparator();
    menu.addAction(tr("Open"), this, [this, &first] { QDesktopServices::openUrl(QUrl::fromLocalFile(QDir(m_sTop).absoluteFilePath(first.text(COL_PATH)))); })
        ->setEnabled(items.size() == 1 && ItemStatus(first) != EFileStatus::Deleted);
    menu.exec(m_pFileList->viewport()->mapToGlobal(pos));
}

void CCommitDialog::CompareWithBase(QTreeWidgetItem &item)
{
    // As in TortoiseGit, the base is HEAD; a renamed file has its old path there. The diff window shows an empty side for a file
    // that HEAD or the working tree does not have: an added, an unversioned or a deleted file.
    const QStringList gitPaths = ItemGitPaths(item);
    diff_dialog::Start(m_sTop, QStringLiteral("HEAD:") + gitPaths.last(), QDir(m_sTop).absoluteFilePath(gitPaths.first()));
}

void CCommitDialog::ShowUnifiedDiff(const QList<QTreeWidgetItem *> &items)
{
    QByteArray diff;
    QStringList headPaths;
    for (const QTreeWidgetItem *pItem : items)
    {
        const EFileStatus nStatus = ItemStatus(*pItem);
        // HEAD does not have a new file: the diff shows its full contents.
        if ( nStatus == EFileStatus::Unversioned || nStatus == EFileStatus::Added )
        {
            diff += git_util::Run(m_sTop, {"diff", "--no-index", "--", "/dev/null", pItem->text(COL_PATH)}).m_output;
            continue;
        }
        headPaths += ItemGitPaths(*pItem);
    }
    // Without a path, git shows the diff of the full repository.
    if ( !headPaths.isEmpty() )
    {
        diff += git_util::Run(m_sTop, QStringList{"diff", "HEAD", "--"} + headPaths).m_output;
    }

    const QString sTitle = items.size() == 1 ? items.first()->text(COL_PATH) : tr("%1 files").arg(items.size());
    diff_window::Show(tr("%1 - Diff").arg(sTitle), QString::fromUtf8(diff), *this);
}

void CCommitDialog::Revert(const QList<QTreeWidgetItem *> &items)
{
    const QString sQuestion = tr("Do you want to revert %1 file(s)? You will lose all changes since the last commit.").arg(items.size());
    if ( QMessageBox::warning(this, tr("Revert"), sQuestion, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes )
    {
        return;
    }

    // As in TortoiseGit, an added file stays on the disk and becomes unversioned.
    QStringList addedPaths, changedPaths;
    for (const QTreeWidgetItem *pItem : items)
    {
        (ItemStatus(*pItem) == EFileStatus::Added ? addedPaths : changedPaths) += ItemGitPaths(*pItem);
    }
    QString sError;
    if ( !addedPaths.isEmpty() )
    {
        sError += git_util::Run(m_sTop, QStringList{"restore", "--staged", "--"} + addedPaths).m_sError;
    }
    if ( !changedPaths.isEmpty() )
    {
        sError += git_util::Run(m_sTop, QStringList{"restore", "--source=HEAD", "--staged", "--worktree", "--"} + changedPaths).m_sError;
    }
    if ( !sError.isEmpty() )
    {
        QMessageBox::critical(this, tr("Revert"), sError);
    }
    LoadStatus();
}

void CCommitDialog::Commit(bool bKeepOpen, bool bPush)
{
    const QString sMessage = m_pMessage->toPlainText();
    if ( sMessage.trimmed().isEmpty() )
    {
        QMessageBox::warning(this, tr("Commit"), tr("Please enter a message."));
        return;
    }

    // As TortoiseGit: the index gets the checked files, then a commit of the whole index. "git commit --only <paths>"
    // reads and compares each file of the repository two times, one after the other (95 s on 27189 files of the share);
    // the plain commit compares them one time, in parallel threads (2.5 s).
    QStringList addPaths;       // checked files with their content: git add -A
    QStringList removePaths;    // checked deleted files: git rm --cached
    QStringList resetPaths;     // unchecked files of the repository: the index gets their HEAD version
    QStringList readdPaths;     // unchecked added files and new names: in the index again after the commit
    QStringList reremovePaths;  // unchecked removals from the index: removed again after the commit
    // A commit that completes a merge has the full index: the unchecked files stay in it.
    const bool bMerge = git_util::Run(m_sTop, {"rev-parse", "-q", "--verify", "MERGE_HEAD"}).m_bOk;
    for (int i = 0; i < m_pFileList->topLevelItemCount(); ++i)
    {
        const QTreeWidgetItem &item = *m_pFileList->topLevelItem(i);
        const QStringList gitPaths = ItemGitPaths(item);
        const EFileStatus nStatus = ItemStatus(item);
        if ( item.checkState(COL_PATH) == Qt::Checked )
        {
            // A rename in the index: the old name is not in the index any more, only the new name needs the add.
            (nStatus == EFileStatus::Deleted ? removePaths : addPaths) << gitPaths.first();
            continue;
        }
        // An unchecked conflict stays in the index: git refuses the commit, as TortoiseGit does before it.
        if ( bMerge || nStatus == EFileStatus::Unversioned || nStatus == EFileStatus::Conflict )
        {
            continue;
        }
        resetPaths += gitPaths;
        if ( nStatus == EFileStatus::Added || nStatus == EFileStatus::Renamed )
        {
            readdPaths << gitPaths.first();
        }
        // A rename: the old name; a deleted file that is still in the working tree: a removal with "git rm --cached".
        if ( nStatus == EFileStatus::Renamed || (nStatus == EFileStatus::Deleted && QFileInfo::exists(QDir(m_sTop).filePath(gitPaths.first()))) )
        {
            reremovePaths << gitPaths.last();
        }
    }
    if ( addPaths.isEmpty() && removePaths.isEmpty() && !m_pAmend->isChecked() )
    {
        QMessageBox::information(this, tr("Commit"), tr("Nothing to commit: no file is selected."));
        return;
    }
    recent_messages::Add(m_sTop, sMessage.trimmed());

    QTemporaryFile messageFile, addFile, removeFile, resetFile;
    WriteFile(messageFile, sMessage.toUtf8());
    QList<QStringList> commands;
    const QString sNewBranch = m_pNewBranchName->text().trimmed();
    if ( m_pNewBranch->isChecked() )
    {
        // As in TortoiseGit, the branch starts before the commit. git examines the name: an empty name,
        // a name that is not valid and the name of a branch that exists stop the commands here.
        commands << QStringList{"switch", "-c", sNewBranch};
    }
    QStringList commit {"commit", "-F", messageFile.fileName()};
    if ( m_pAmend->isChecked() )
    {
        commit << "--amend";
    }
    if ( m_pSetAuthorDate->isChecked() )
    {
        commit << QStringLiteral("--date=") + m_pAuthorDate->dateTime().toString(Qt::ISODate);
    }
    if ( m_pSetAuthor->isChecked() )
    {
        commit << QStringLiteral("--author=") + m_pAuthor->text();
    }
    if ( !addPaths.isEmpty() )
    {
        commands << QStringList{"add", "-A"} + PathspecFile(addFile, addPaths);
    }
    if ( !removePaths.isEmpty() )
    {
        commands << QStringList{"rm", "--cached", "-q", "--ignore-unmatch"} + PathspecFile(removeFile, removePaths);
    }
    // --no-refresh: git does not compare the other files of the repository; the commit does it.
    if ( !resetPaths.isEmpty() )
    {
        commands << QStringList{"reset", "-q", "--no-refresh"} + PathspecFile(resetFile, resetPaths);
    }
    commands << commit;
    if ( bPush )
    {
        QStringList push {"push"};
        if ( m_pNewBranch->isChecked() )
        {
            // A new branch has no remote branch. It goes to the remote of the branch that it starts from.
            const QString sRemote = git_util::Text(m_sTop, {"config", "--get", "branch." + m_pBranchName->text() + ".remote"});
            if ( !sRemote.isEmpty() )
            {
                push << "--set-upstream" << sRemote << sNewBranch;
            }
        }
        commands << push;
    }

    CRunDialog runDialog(m_sTop, commands, *this);
    const bool bDone = runDialog.exec() == QDialog::Accepted;
    // As TortoiseGit, also after an error: the unchecked added files, new names and removals go back into the index.
    if ( !readdPaths.isEmpty() )
    {
        QTemporaryFile readdFile;
        git_util::Run(m_sTop, QStringList{"add", "--ignore-errors"} + PathspecFile(readdFile, readdPaths));
    }
    if ( !reremovePaths.isEmpty() )
    {
        QTemporaryFile reremoveFile;
        git_util::Run(m_sTop, QStringList{"rm", "--cached", "-q", "--ignore-unmatch"} + PathspecFile(reremoveFile, reremovePaths));
    }
    if ( bDone && !bKeepOpen )
    {
        accept();
        return;
    }

    // The dialog stays open: after "ReCommit" for the next commit, after an error with the message for a new try.
    if ( bDone )
    {
        m_pAmend->setChecked(false);
        m_pMessage->clear();
    }
    // The new branch can exist also after an error of a later command: then the next commit goes to it.
    if ( m_pNewBranch->isChecked() && UpdateBranch() == sNewBranch )
    {
        m_pNewBranch->setChecked(false);
        m_pNewBranchName->clear();
    }
    LoadStatus();
}
