#include "RepoBrowserDialog.h"

#include <QApplication>
#include <QClipboard>
#include <QCollator>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QMimeDatabase>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QSplitter>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include "RunDialog.h"
#include "diff_dialog.h"
#include "git_util.h"

enum
{
    COL_NAME,
    COL_EXTENSION,
    COL_SIZE
};

// Data of a list item, in COL_NAME, and of a tree item.
static const int ROLE_INDEX = Qt::UserRole;       // list: index in the entries of the folder
static const int ROLE_PATH = Qt::UserRole + 1;    // tree: path of the folder
static const int ROLE_LOADED = Qt::UserRole + 2;  // tree: the subfolders are in the tree

// The size as Windows shows it in TortoiseGit: "385 bytes", "2.45 KB", "16.2 KB", "128 KB".
static QString SizeText(qint64 nBytes)
{
    if ( nBytes < 1024 )
    {
        return QStringLiteral("%1 bytes").arg(nBytes);
    }
    static const char *const units[] = {"KB", "MB", "GB", "TB"};
    double dValue = double(nBytes) / 1024;
    int nUnit = 0;
    while ( dValue >= 1024 && nUnit < 3 )
    {
        dValue /= 1024;
        ++nUnit;
    }
    return QString::number(dValue, 'f', dValue < 10 ? 2 : dValue < 100 ? 1 : 0) + QLatin1Char(' ') + QLatin1String(units[nUnit]);
}

// Names in the order of the Windows Explorer, as TortoiseGit sorts them: the numbers in a name by value ("file2" before "file10").
static const QCollator &NameCollator()
{
    static const QCollator collator = []
    {
        QCollator c;
        c.setNumericMode(true);
        c.setCaseSensitivity(Qt::CaseInsensitive);
        return c;
    }();
    return collator;
}

namespace
{
// An item of the list: folders and submodules come before the files in both sort orders, as in TortoiseGit.
class CRepoListItem final : public QTreeWidgetItem
{
// Construction
public:
    CRepoListItem(QTreeWidget &list, const CRepoEntry &entry)
        : QTreeWidgetItem(&list)
        , m_bFile(entry.m_nKind == ERepoKind::File)
        , m_nSize(entry.m_nSize)
    {
    }

// Operations
public:
    bool operator<(const QTreeWidgetItem &other) const override
    {
        const auto &otherItem = static_cast<const CRepoListItem &>(other);
        if ( m_bFile != otherItem.m_bFile )
        {
            // Qt turns the result round for the descending order.
            return (treeWidget()->header()->sortIndicatorOrder() == Qt::AscendingOrder) != m_bFile;
        }
        const int nColumn = treeWidget()->sortColumn();
        if ( nColumn == COL_SIZE )
        {
            return m_nSize < otherItem.m_nSize;
        }
        return NameCollator().compare(text(nColumn), other.text(nColumn)) < 0;
    }

// Attributes
private:
    const bool m_bFile;
    const qint64 m_nSize;
};
}

static QIcon EntryIcon(const CRepoEntry &entry)
{
    if ( entry.m_nKind == ERepoKind::Folder )
    {
        return QIcon::fromTheme(QStringLiteral("folder"));
    }
    if ( entry.m_nKind == ERepoKind::Submodule )
    {
        return QIcon::fromTheme(QStringLiteral("folder-git"), QIcon::fromTheme(QStringLiteral("folder")));
    }
    static const QMimeDatabase mimeDatabase;
    const QMimeType mimeType = mimeDatabase.mimeTypeForFile(entry.m_sName, QMimeDatabase::MatchExtension);
    return QIcon::fromTheme(mimeType.iconName(), QIcon::fromTheme(mimeType.genericIconName()));
}

CRepoBrowserDialog::CRepoBrowserDialog(const QString &sTop, const QString &sPath, const QString &sRevision)
    : m_sTop(sTop)
    , m_sRevision(sRevision)
{
    setWindowTitle(tr("%1 - Repository Browser").arg(QDir::toNativeSeparators(sTop)));
    setWindowFlags(windowFlags() | Qt::WindowMinMaxButtonsHint);

    m_pPath = new QLabel;
    m_pPath->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_pRevision = new QPushButton(m_sRevision);
    m_pRevision->setToolTip(tr("Select a revision in the log"));
    auto *pTopRow = new QHBoxLayout;
    pTopRow->addWidget(new QLabel(tr("Path:")));
    pTopRow->addWidget(m_pPath, 1);
    pTopRow->addWidget(new QLabel(tr("Revision:")));
    pTopRow->addWidget(m_pRevision, 1);

    m_pTree = new QTreeWidget;
    m_pTree->setHeaderHidden(true);
    m_pTree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_pList = new QTreeWidget;
    m_pList->setRootIsDecorated(false);
    m_pList->setHeaderLabels({tr("Filename"), tr("Extension"), tr("Size")});
    m_pList->headerItem()->setTextAlignment(COL_SIZE, Qt::AlignRight | Qt::AlignVCenter);
    m_pList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_pList->setContextMenuPolicy(Qt::CustomContextMenu);
    m_pList->setSortingEnabled(true);
    m_pList->sortByColumn(COL_NAME, Qt::AscendingOrder);
    // Fixed widths, as in TortoiseGit: the size stays next to the extension.
    m_pList->header()->setStretchLastSection(false);
    m_pList->header()->resizeSection(COL_NAME, 260);
    m_pList->header()->resizeSection(COL_EXTENSION, 160);
    m_pList->header()->resizeSection(COL_SIZE, 110);
    auto *pSplitter = new QSplitter;
    pSplitter->addWidget(m_pTree);
    pSplitter->addWidget(m_pList);
    pSplitter->setStretchFactor(1, 2);

    m_pInfo = new QLabel;
    auto *pButtons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *pBottomRow = new QHBoxLayout;
    pBottomRow->addWidget(m_pInfo, 1);
    pBottomRow->addWidget(pButtons);

    auto *pLayout = new QVBoxLayout(this);
    pLayout->addLayout(pTopRow);
    pLayout->addWidget(pSplitter, 1);
    pLayout->addLayout(pBottomRow);

    resize(1000, 650);
    const QSettings settings;
    restoreGeometry(settings.value(QStringLiteral("geometry")).toByteArray());
    pSplitter->restoreState(settings.value(QStringLiteral("splitter")).toByteArray());
    connect(this, &QDialog::finished, pSplitter, [pSplitter] { QSettings().setValue(QStringLiteral("splitter"), pSplitter->saveState()); });

    connect(m_pTree, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem *pItem) { AddSubfolders(*pItem); });
    connect(m_pTree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *pCurrent)
    {
        // Load() clears the tree: then no item is current.
        if ( pCurrent != nullptr )
        {
            // The list reads the entries of the folder anyway: the tree then knows if the folder has subfolders.
            AddSubfolders(*pCurrent);
            FillList(pCurrent->data(0, ROLE_PATH).toString());
        }
    });
    connect(m_pList, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *pItem) { OpenEntry(EntryOf(*pItem)); });
    connect(m_pList, &QTreeWidget::itemSelectionChanged, this, &CRepoBrowserDialog::UpdateInfo);
    connect(m_pList, &QTreeWidget::customContextMenuRequested, this, &CRepoBrowserDialog::OnListMenu);
    connect(m_pTree, &QTreeWidget::customContextMenuRequested, this, &CRepoBrowserDialog::OnTreeMenu);
    connect(m_pRevision, &QPushButton::clicked, this, &CRepoBrowserDialog::ChooseRevision);
    connect(&m_logProc, &QProcess::finished, this, &CRepoBrowserDialog::OnLogFinished);
    connect(pButtons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    // F5 reads the revision again, as in TortoiseGit.
    new QShortcut(QKeySequence(Qt::Key_F5), this, this, [this] { Load(m_sFolder); });

    Load(sPath);
}

CRepoBrowserDialog::~CRepoBrowserDialog()
{
    QSettings().setValue(QStringLiteral("geometry"), saveGeometry());
    // The log dialog of the revision button must not call OnLogFinished while the members are destroyed.
    m_logProc.disconnect(this);
    git_util::Stop(m_logProc);
}

// Reads the revision again and shows sPath: a folder, or a file in its folder.
void CRepoBrowserDialog::Load(const QString &sPath)
{
    m_entries.clear();
    m_pTree->clear();
    m_pList->clear();
    if ( !git_util::Run(m_sTop, {"rev-parse", "--verify", "--quiet", m_sRevision + QStringLiteral("^{tree}")}).m_bOk )
    {
        m_pInfo->setText(tr("\"%1\" is not a revision of the repository.").arg(m_sRevision));
        return;
    }
    auto *pRoot = new QTreeWidgetItem(m_pTree, {QStringLiteral("/")});
    pRoot->setIcon(0, QIcon::fromTheme(QStringLiteral("folder")));
    pRoot->setData(0, ROLE_PATH, QString());
    AddSubfolders(*pRoot);
    pRoot->setExpanded(true);

    // A file shows in the list of its folder.
    const QString sParent = sPath.contains(QLatin1Char('/')) ? sPath.section(QLatin1Char('/'), 0, -2) : QString();
    const QList<CRepoEntry> &parentEntries = Entries(sParent);
    const auto file = std::find_if(parentEntries.cbegin(), parentEntries.cend(), [&sPath](const CRepoEntry &entry)
    {
        return entry.m_sPath == sPath && entry.m_nKind == ERepoKind::File;
    });
    if ( file == parentEntries.cend() )
    {
        ShowFolder(sPath);
        return;
    }
    const QString sFileName = file->m_sName;
    ShowFolder(sParent);
    const QList<QTreeWidgetItem *> found = m_pList->findItems(sFileName, Qt::MatchExactly, COL_NAME);
    if ( !found.isEmpty() )
    {
        m_pList->setCurrentItem(found.first());
    }
}

const QList<CRepoEntry> &CRepoBrowserDialog::Entries(const QString &sFolder)
{
    const auto cached = m_entries.constFind(sFolder);
    if ( cached != m_entries.cend() )
    {
        return cached.value();
    }
    QList<CRepoEntry> &entries = m_entries[sFolder];
    QStringList args{"ls-tree", "-l", "-z", m_sRevision};
    if ( !sFolder.isEmpty() )
    {
        args << sFolder + QLatin1Char('/');
    }
    // "<mode> <type> <object> <size>\t<path>": the size is "-" for a folder and a submodule.
    for (const QByteArray &record : git_util::Run(m_sTop, args).m_output.split('\0'))
    {
        const qsizetype nTab = record.indexOf('\t');
        if ( nTab < 0 )
        {
            continue;
        }
        const QList<QByteArray> fields = record.left(nTab).simplified().split(' ');
        CRepoEntry entry;
        entry.m_sPath = QString::fromUtf8(record.mid(nTab + 1));
        entry.m_sName = entry.m_sPath.section(QLatin1Char('/'), -1);
        entry.m_hash = fields[2];
        entry.m_nKind = fields[1] == "tree" ? ERepoKind::Folder : fields[1] == "commit" ? ERepoKind::Submodule : ERepoKind::File;
        entry.m_nSize = fields[3].toLongLong();
        entries << entry;
    }
    return entries;
}

void CRepoBrowserDialog::AddSubfolders(QTreeWidgetItem &item)
{
    if ( item.data(0, ROLE_LOADED).toBool() )
    {
        return;
    }
    item.setData(0, ROLE_LOADED, true);
    QList<const CRepoEntry *> folders;
    for (const CRepoEntry &entry : Entries(item.data(0, ROLE_PATH).toString()))
    {
        if ( entry.m_nKind == ERepoKind::Folder )
        {
            folders << &entry;
        }
    }
    std::sort(folders.begin(), folders.end(), [](const CRepoEntry *pA, const CRepoEntry *pB) { return NameCollator().compare(pA->m_sName, pB->m_sName) < 0; });
    for (const CRepoEntry *pFolder : folders)
    {
        auto *pChild = new QTreeWidgetItem(&item, {pFolder->m_sName});
        pChild->setIcon(0, EntryIcon(*pFolder));
        pChild->setData(0, ROLE_PATH, pFolder->m_sPath);
        // The subfolders of a folder are read when it opens: until then it shows the sign to open it.
        pChild->setChildIndicatorPolicy(QTreeWidgetItem::ShowIndicator);
    }
    item.setChildIndicatorPolicy(QTreeWidgetItem::DontShowIndicatorWhenChildless);
}

// Selects the folder in the tree and opens the folders above it. A folder that the revision does not have stops at its deepest parent.
void CRepoBrowserDialog::ShowFolder(const QString &sFolder)
{
    QTreeWidgetItem *pItem = m_pTree->topLevelItem(0);
    for (const QString &sName : sFolder.split(QLatin1Char('/'), Qt::SkipEmptyParts))
    {
        AddSubfolders(*pItem);
        QTreeWidgetItem *pChild = nullptr;
        for (int i = 0; i < pItem->childCount() && pChild == nullptr; ++i)
        {
            pChild = pItem->child(i)->text(0) == sName ? pItem->child(i) : nullptr;
        }
        if ( pChild == nullptr )
        {
            break;
        }
        pItem->setExpanded(true);
        pItem = pChild;
    }
    m_pTree->setCurrentItem(pItem);
    m_pTree->scrollToItem(pItem);
}

void CRepoBrowserDialog::FillList(const QString &sFolder)
{
    m_sFolder = sFolder;
    m_pPath->setText(QLatin1Char('/') + sFolder);
    m_pList->setSortingEnabled(false);
    m_pList->clear();
    const QList<CRepoEntry> &entries = Entries(sFolder);
    for (qsizetype i = 0; i < entries.size(); ++i)
    {
        const CRepoEntry &entry = entries[i];
        auto *pItem = new CRepoListItem(*m_pList, entry);
        pItem->setText(COL_NAME, entry.m_sName);
        pItem->setIcon(COL_NAME, EntryIcon(entry));
        pItem->setData(COL_NAME, ROLE_INDEX, int(i));
        if ( entry.m_nKind == ERepoKind::File )
        {
            // The extension of TortoiseGit: from the last dot, also for ".gitignore".
            const qsizetype nDot = entry.m_sName.lastIndexOf(QLatin1Char('.'));
            pItem->setText(COL_EXTENSION, nDot >= 0 ? entry.m_sName.mid(nDot) : QString());
            pItem->setText(COL_SIZE, SizeText(entry.m_nSize));
            pItem->setTextAlignment(COL_SIZE, Qt::AlignRight | Qt::AlignVCenter);
        }
    }
    m_pList->setSortingEnabled(true);
    UpdateInfo();
}

const CRepoEntry &CRepoBrowserDialog::EntryOf(const QTreeWidgetItem &item) const
{
    return m_entries.constFind(m_sFolder).value().at(item.data(COL_NAME, ROLE_INDEX).toInt());
}

QList<const CRepoEntry *> CRepoBrowserDialog::SelectedEntries() const
{
    QList<const CRepoEntry *> entries;
    for (const QTreeWidgetItem *pItem : m_pList->selectedItems())
    {
        entries << &EntryOf(*pItem);
    }
    return entries;
}

void CRepoBrowserDialog::UpdateInfo()
{
    const QList<const CRepoEntry *> selected = SelectedEntries();
    if ( selected.size() > 1 )
    {
        m_pInfo->setText(tr("%1 items selected").arg(selected.size()));
        return;
    }
    if ( selected.size() == 1 )
    {
        const CRepoEntry &entry = *selected.first();
        m_pInfo->setText(entry.m_nKind == ERepoKind::File ? tr("%1, %2").arg(entry.m_sName, SizeText(entry.m_nSize))
                         : entry.m_nKind == ERepoKind::Submodule ? tr("Submodule \"%1\", revision %2").arg(entry.m_sName, QString::fromLatin1(entry.m_hash))
                                                                 : entry.m_sName);
        return;
    }
    int nFiles = 0;
    int nSubmodules = 0;
    // Load() with a wrong revision has no entries.
    const QList<CRepoEntry> entries = m_entries.value(m_sFolder);
    for (const CRepoEntry &entry : entries)
    {
        nFiles += entry.m_nKind == ERepoKind::File ? 1 : 0;
        nSubmodules += entry.m_nKind == ERepoKind::Submodule ? 1 : 0;
    }
    m_pInfo->setText(tr("Showing %1 files, %2 submodules and %3 folders, %4 items in total")
                         .arg(nFiles).arg(nSubmodules).arg(entries.size() - nFiles - nSubmodules).arg(entries.size()));
}

void CRepoBrowserDialog::OpenEntry(const CRepoEntry &entry)
{
    switch ( entry.m_nKind )
    {
    case ERepoKind::Folder:
        ShowFolder(entry.m_sPath);
        break;
    case ERepoKind::Submodule:
        // A submodule is another repository: the file manager shows its folder.
        QDesktopServices::openUrl(QUrl::fromLocalFile(QDir(m_sTop).absoluteFilePath(entry.m_sPath)));
        break;
    case ERepoKind::File:
        QDesktopServices::openUrl(QUrl::fromLocalFile(SaveTempFile(entry)));
        break;
    }
}

// The file of the revision in the temporary folder of the dialog, read-only as in TortoiseGit.
QString CRepoBrowserDialog::SaveTempFile(const CRepoEntry &entry)
{
    const QString sFolder = m_tempDir.path() + QLatin1Char('/') + QString::fromLatin1(entry.m_hash.left(8));
    QDir().mkpath(sFolder);
    const QString sFile = sFolder + QLatin1Char('/') + entry.m_sName;
    QFile file(sFile);
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    file.open(QIODevice::WriteOnly);
    file.write(git_util::Run(m_sTop, {"cat-file", "blob", QString::fromLatin1(entry.m_hash)}).m_output);
    file.close();
    file.setPermissions(QFile::ReadOwner);
    return sFile;
}

void CRepoBrowserDialog::ChooseRevision()
{
    // As in TortoiseGit, the revision button opens the log to select a revision.
    setEnabled(false);
    m_logProc.start(QCoreApplication::applicationDirPath() + QStringLiteral("/git-log-dialog"), {QStringLiteral("--select"), m_sTop});
}

void CRepoBrowserDialog::OnLogFinished()
{
    setEnabled(true);
    const QString sRevision = QString::fromLatin1(m_logProc.readAllStandardOutput()).trimmed();
    // Cancel in the log dialog gives no revision.
    if ( sRevision.isEmpty() )
    {
        return;
    }
    m_sRevision = sRevision;
    m_pRevision->setText(sRevision);
    Load(m_sFolder);
}

void CRepoBrowserDialog::ShowLog(const QString &sPath)
{
    QProcess::startDetached(QCoreApplication::applicationDirPath() + QStringLiteral("/git-log-dialog"), {QDir(m_sTop).absoluteFilePath(sPath)});
}

void CRepoBrowserDialog::CopyHashes(const QList<const CRepoEntry *> &entries)
{
    QStringList hashes;
    for (const CRepoEntry *pEntry : entries)
    {
        hashes << QString::fromLatin1(pEntry->m_hash);
    }
    QApplication::clipboard()->setText(hashes.join(QLatin1Char('\n')));
}

// The menu of TortoiseGit for the selected entries of the list.
void CRepoBrowserDialog::OnListMenu(const QPoint &pos)
{
    const QList<const CRepoEntry *> entries = SelectedEntries();
    // A click on the empty part of the list.
    if ( entries.isEmpty() )
    {
        return;
    }
    const bool bOne = entries.size() == 1;
    const bool bFiles = std::all_of(entries.cbegin(), entries.cend(), [](const CRepoEntry *pEntry) { return pEntry->m_nKind == ERepoKind::File; });
    const CRepoEntry &first = *entries.first();

    QMenu menu(this);
    if ( bOne )
    {
        QAction *pOpen = menu.addAction(tr("Open"), this, [this, &first] { OpenEntry(first); });
        menu.setDefaultAction(pOpen);
        // Not each style draws the default action in bold.
        QFont boldFont = pOpen->font();
        boldFont.setBold(true);
        pOpen->setFont(boldFont);
        menu.addSeparator();
        if ( bFiles )
        {
            menu.addAction(tr("Compare with working tree"), this, [this, &first]
            {
                diff_dialog::Start(m_sTop, m_sRevision + QLatin1Char(':') + first.m_sPath, QDir(m_sTop).absoluteFilePath(first.m_sPath));
            });
            menu.addSeparator();
        }
        menu.addAction(tr("Show log"), this, [this, &first] { ShowLog(first.m_sPath); });
        if ( bFiles )
        {
            // As in TortoiseGit: the blame of the file in the revision of the browser.
            menu.addAction(tr("Blame..."), this, [this, &first]
            {
                QProcess::startDetached(QCoreApplication::applicationDirPath() + QStringLiteral("/git-blame-dialog"), {QDir(m_sTop).absoluteFilePath(first.m_sPath), m_sRevision});
            });
            menu.addSeparator();
            menu.addAction(tr("Save revision to..."), this, [this, &first]
            {
                const QString sFile = QFileDialog::getSaveFileName(this, tr("Save revision to"), QDir::home().filePath(first.m_sName));
                // Cancel gives no file.
                if ( sFile.isEmpty() )
                {
                    return;
                }
                QFile file(sFile);
                if ( !file.open(QIODevice::WriteOnly) )
                {
                    QMessageBox::warning(this, windowTitle(), tr("Cannot write %1: %2").arg(sFile, file.errorString()));
                    return;
                }
                file.write(git_util::Run(m_sTop, {"cat-file", "blob", QString::fromLatin1(first.m_hash)}).m_output);
            });
        }
        menu.addSeparator();
    }
    if ( bFiles )
    {
        menu.addAction(tr("Revert to this revision"), this, [this, &entries]
        {
            QStringList args{"checkout", m_sRevision, "--"};
            for (const CRepoEntry *pEntry : entries)
            {
                args << pEntry->m_sPath;
            }
            CRunDialog runDialog(m_sTop, {args}, *this);
            runDialog.exec();
        });
        menu.addSeparator();
    }
    if ( bOne && bFiles )
    {
        menu.addAction(tr("Prepare diff"), this, [this, &first]
        {
            m_sDiffPath = first.m_sPath;
            m_sDiffRevision = m_sRevision;
        });
        if ( !m_sDiffPath.isEmpty() )
        {
            menu.addAction(tr("Diff with \"%1:%2\"").arg(m_sDiffPath.section(QLatin1Char('/'), -1), m_sDiffRevision.left(8)), this, [this, &first]
            {
                diff_dialog::Start(m_sTop, m_sDiffRevision + QLatin1Char(':') + m_sDiffPath, m_sRevision + QLatin1Char(':') + first.m_sPath);
            });
        }
        menu.addSeparator();
    }
    menu.addAction(tr("Copy to clipboard"), this, [&entries]
    {
        QStringList names;
        for (const CRepoEntry *pEntry : entries)
        {
            names << pEntry->m_sName;
        }
        QApplication::clipboard()->setText(names.join(QLatin1Char('\n')));
    });
    menu.addAction(tr("Copy SHA-1 to clipboard"), this, [this, &entries] { CopyHashes(entries); });
    menu.exec(m_pList->viewport()->mapToGlobal(pos));
}

void CRepoBrowserDialog::OnTreeMenu(const QPoint &pos)
{
    const QTreeWidgetItem *pItem = m_pTree->itemAt(pos);
    // A click on the empty part of the tree.
    if ( pItem == nullptr )
    {
        return;
    }
    const QString sPath = pItem->data(0, ROLE_PATH).toString();
    QMenu menu(this);
    menu.addAction(tr("Show log"), this, [this, sPath] { ShowLog(sPath); });
    menu.addAction(tr("Copy to clipboard"), this, [sPath] { QApplication::clipboard()->setText(QLatin1Char('/') + sPath); });
    menu.exec(m_pTree->viewport()->mapToGlobal(pos));
}
