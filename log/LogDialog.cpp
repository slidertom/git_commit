#include "LogDialog.h"

#include <algorithm>

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDateEdit>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollBar>
#include <QSettings>
#include <QShortcut>
#include <QSplitter>
#include <QToolButton>
#include <QTableView>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include "RunDialog.h"
#include "CreateBranchTagDialog.h"
#include "StatisticsDialog.h"
#include "SwitchDialog.h"
#include "diff_dialog.h"
#include "diff_window.h"
#include "file_status.h"
#include "git_util.h"
#include "repository.h"

// Columns of the list of changed files.
enum
{
    FILE_PATH,
    FILE_EXTENSION,
    FILE_STATUS,
    FILE_LINES_ADDED,
    FILE_LINES_REMOVED
};

// Data of a changed file, in FILE_PATH.
static const int ROLE_GIT_PATHS = Qt::UserRole;

// Stops a git command of an earlier request. Its finished() signal comes with QProcess::CrashExit.
static QToolButton *NewMenuButton(const QString &sText, QMenu &menu)
{
    auto *pButton = new QToolButton;
    pButton->setText(sText);
    pButton->setMenu(&menu);
    pButton->setPopupMode(QToolButton::InstantPopup);
    return pButton;
}

CLogDialog::CLogDialog(const QString &sTop, const QStringList &paths, const QString &sTitlePath)
    : m_sTop(sTop)
    , m_paths(paths)
{
    setWindowTitle(tr("%1 - Log Messages").arg(sTitlePath));
    setWindowFlags(windowFlags() | Qt::WindowMinMaxButtonsHint);
    QSettings settings;
    const QString sRepoKey = repository::SettingsKey(m_sTop);

    m_pFrom = new QDateEdit;
    m_pTo = new QDateEdit;
    for (QDateEdit *pEdit : {m_pFrom, m_pTo})
    {
        pEdit->setCalendarPopup(true);
        pEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    }
    m_pSearch = new QLineEdit;
    m_pSearch->setClearButtonEnabled(true);
    m_pSearch->setPlaceholderText(tr("Filter: words of the message, the author, the SHA-1 or the refs. -word: without it"));
    auto *pTopRow = new QHBoxLayout;
    pTopRow->addWidget(new QLabel(tr("From:")));
    pTopRow->addWidget(m_pFrom);
    pTopRow->addWidget(new QLabel(tr("To:")));
    pTopRow->addWidget(m_pTo);
    pTopRow->addWidget(m_pSearch, 1);

    m_filter.setSourceModel(&m_model);
    // A table view, not a tree view: a tree view lays out all rows again after each new part of the revisions.
    m_pList = new QTableView;
    m_pList->setShowGrid(false);
    m_pList->setWordWrap(false);
    m_pList->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_pList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_pList->verticalHeader()->hide();
    m_pList->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_pList->verticalHeader()->setDefaultSectionSize(m_pList->fontMetrics().height() + 6);
    m_pList->horizontalHeader()->setHighlightSections(false);
    m_pList->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_pList->setContextMenuPolicy(Qt::CustomContextMenu);
    m_pList->setItemDelegateForColumn(CLogModel::COL_GRAPH, &m_graphDelegate);
    m_pList->setItemDelegateForColumn(CLogModel::COL_MESSAGE, &m_messageDelegate);
    SetViewModel(m_model);
    QHeaderView *pHeader = m_pList->horizontalHeader();
    pHeader->setStretchLastSection(false);
    pHeader->setSectionResizeMode(CLogModel::COL_MESSAGE, QHeaderView::Stretch);
    pHeader->resizeSection(CLogModel::COL_AUTHOR, 150);
    pHeader->resizeSection(CLogModel::COL_DATE, 190);
    pHeader->resizeSection(CLogModel::COL_HASH, 100);
    // As in TortoiseGit, the SHA-1 column is hidden at the start; the menu of the header shows it.
    pHeader->setSectionHidden(CLogModel::COL_HASH, true);
    pHeader->setContextMenuPolicy(Qt::CustomContextMenu);

    m_pMessage = new QPlainTextEdit;
    m_pMessage->setReadOnly(true);
    m_pFiles = new QTreeWidget;
    m_pFiles->setHeaderLabels({tr("Path"), tr("Extension"), tr("Status"), tr("Lines added"), tr("Lines removed")});
    m_pFiles->setRootIsDecorated(false);
    m_pFiles->setUniformRowHeights(true);
    m_pFiles->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_pFiles->setContextMenuPolicy(Qt::CustomContextMenu);
    m_pFiles->header()->setStretchLastSection(false);
    m_pFiles->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_pFiles->header()->setSectionResizeMode(FILE_PATH, QHeaderView::Stretch);

    m_pSplitter = new QSplitter(Qt::Vertical);
    m_pSplitter->addWidget(m_pList);
    m_pSplitter->addWidget(m_pMessage);
    m_pSplitter->addWidget(m_pFiles);
    m_pSplitter->setChildrenCollapsible(false);
    m_pSplitter->setSizes({420, 130, 190});

    m_pStatus = new QLabel;
    m_pAllBranches = new QCheckBox(tr("All Branches"));
    m_pAllBranches->setChecked(settings.value(QStringLiteral("allBranches/") + sRepoKey).toBool());
    m_pWholeProject = new QCheckBox(tr("Show Whole Project"));
    // The log of the root folder is the log of the whole project.
    m_pWholeProject->setChecked(m_paths.isEmpty() || settings.value(QStringLiteral("wholeProject/") + sRepoKey).toBool());
    m_pWholeProject->setEnabled(!m_paths.isEmpty());

    auto *pWalkMenu = new QMenu(this);
    m_pFirstParent = pWalkMenu->addAction(tr("First Parent"));
    m_pNoMerges = pWalkMenu->addAction(tr("No Merges"));
    m_pFollowRenames = pWalkMenu->addAction(tr("Follow Renames"));
    for (QAction *pAction : {m_pFirstParent, m_pNoMerges, m_pFollowRenames})
    {
        pAction->setCheckable(true);
    }
    // As in TortoiseGit, git follows renames only for a single file.
    m_pFollowRenames->setEnabled(m_paths.size() == 1 && QFileInfo(QDir(m_sTop).filePath(m_paths.first())).isFile());
    auto *pViewMenu = new QMenu(this);
    QAction *pTags = pViewMenu->addAction(tr("Tags"));
    QAction *pLocal = pViewMenu->addAction(tr("Local Branches"));
    QAction *pRemote = pViewMenu->addAction(tr("Remote Branches"));
    for (QAction *pAction : {pTags, pLocal, pRemote})
    {
        pAction->setCheckable(true);
        pAction->setChecked(true);
    }
    const auto updateLabels = [this, pTags, pLocal, pRemote]
    {
        QList<ERefKind> kinds {ERefKind::CurrentBranch, ERefKind::Other};
        if ( pTags->isChecked() )
        {
            kinds << ERefKind::Tag;
        }
        if ( pLocal->isChecked() )
        {
            kinds << ERefKind::LocalBranch;
        }
        if ( pRemote->isChecked() )
        {
            kinds << ERefKind::RemoteBranch;
        }
        m_messageDelegate.SetShownKinds(kinds);
        m_pList->viewport()->update();
    };

    auto *pButtons = new QDialogButtonBox(QDialogButtonBox::Ok);
    auto *pBottomRow = new QHBoxLayout;
    pBottomRow->addWidget(m_pStatus, 1);
    pBottomRow->addWidget(m_pAllBranches);
    pBottomRow->addWidget(m_pWholeProject);
    // The buttons of the TortoiseGit log dialog, in its order. "Refresh" is also F5.
    auto *pRefresh = new QPushButton(tr("Refresh"));
    auto *pStatistics = new QPushButton(tr("Statistics"));
    connect(pRefresh, &QPushButton::clicked, this, &CLogDialog::Reload);
    connect(pStatistics, &QPushButton::clicked, this, &CLogDialog::ShowStatistics);
    pBottomRow->addWidget(pRefresh);
    pBottomRow->addWidget(pStatistics);
    pBottomRow->addWidget(NewMenuButton(tr("Walk Behavior"), *pWalkMenu));
    pBottomRow->addWidget(NewMenuButton(tr("View"), *pViewMenu));
    pBottomRow->addWidget(pButtons);

    auto *pLayout = new QVBoxLayout(this);
    pLayout->addLayout(pTopRow);
    pLayout->addWidget(m_pSplitter, 1);
    pLayout->addLayout(pBottomRow);

    resize(1000, 760);
    restoreGeometry(settings.value("geometry").toByteArray());
    m_pSplitter->restoreState(settings.value("splitter").toByteArray());

    m_detailsTimer.setSingleShot(true);
    m_detailsTimer.setInterval(60);
    m_filterTimer.setSingleShot(true);
    m_filterTimer.setInterval(250);
    m_flushTimer.setSingleShot(true);
    m_flushTimer.setInterval(200);
    connect(&m_logProc, &QProcess::readyReadStandardOutput, this, &CLogDialog::OnLogOutput);
    connect(&m_logProc, &QProcess::finished, this, &CLogDialog::OnLogFinished);
    connect(&m_messageProc, &QProcess::finished, this, [this](int, QProcess::ExitStatus nExitStatus)
    {
        if ( nExitStatus == QProcess::NormalExit )
        {
            m_pMessage->setPlainText(QString::fromUtf8(m_messageProc.readAllStandardOutput()));
        }
    });
    connect(&m_nameStatusProc, &QProcess::finished, this, &CLogDialog::OnNameStatusFinished);
    connect(&m_numstatProc, &QProcess::finished, this, &CLogDialog::OnNumstatFinished);
    connect(&m_detailsTimer, &QTimer::timeout, this, &CLogDialog::LoadDetails);
    connect(&m_filterTimer, &QTimer::timeout, this, &CLogDialog::ApplyFilter);
    connect(&m_flushTimer, &QTimer::timeout, this, &CLogDialog::FlushLog);
    connect(m_pSearch, &QLineEdit::textChanged, &m_filterTimer, qOverload<>(&QTimer::start));
    connect(m_pFrom, &QDateEdit::dateChanged, this, &CLogDialog::ApplyFilter);
    connect(m_pTo, &QDateEdit::dateChanged, this, &CLogDialog::ApplyFilter);
    connect(m_pList, &QTableView::customContextMenuRequested, this, &CLogDialog::OnRevisionMenu);
    connect(m_pFiles, &QTreeWidget::customContextMenuRequested, this, &CLogDialog::OnFileMenu);
    // As in TortoiseGit, a double-click is "Compare with base".
    connect(m_pFiles, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *pItem) { CompareWithBase(*pItem); });
    // As in TortoiseGit, a width of the graph column that the user sets by hand stays. A double-click on the edge of the
    // column gives the width from the lanes again.
    m_nGraphWidth = settings.value("graphWidth", 0).toInt();
    if ( m_nGraphWidth > 0 )
    {
        SetGraphWidth(m_nGraphWidth);
    }
    connect(pHeader, &QHeaderView::sectionResized, this, [this](int nColumn, int nOldWidth, int nWidth)
    {
        // A hidden column has the width 0: hide and show are no widths by hand.
        if ( nColumn != CLogModel::COL_GRAPH || m_bSetGraphWidth || nOldWidth == 0 || nWidth == 0 )
        {
            return;
        }
        m_nGraphWidth = nWidth;
        QSettings().setValue("graphWidth", nWidth);
    });
    connect(pHeader, &QHeaderView::sectionHandleDoubleClicked, this, [this](int nColumn)
    {
        if ( nColumn != CLogModel::COL_GRAPH )
        {
            return;
        }
        m_nGraphWidth = 0;
        QSettings().remove("graphWidth");
        UpdateGraphWidth();
    });
    // New rows, a scroll and a new height of the list change the rows on the screen.
    connect(m_pList->verticalScrollBar(), &QScrollBar::valueChanged, this, &CLogDialog::UpdateGraphWidth);
    connect(m_pList->verticalScrollBar(), &QScrollBar::rangeChanged, this, &CLogDialog::UpdateGraphWidth);
    connect(pHeader, &QHeaderView::customContextMenuRequested, this, [this, pHeader](const QPoint &pos)
    {
        QMenu menu(this);
        for (int nColumn : {CLogModel::COL_GRAPH, CLogModel::COL_AUTHOR, CLogModel::COL_DATE, CLogModel::COL_HASH})
        {
            QAction *pAction = menu.addAction(m_model.headerData(nColumn, Qt::Horizontal).toString());
            pAction->setCheckable(true);
            pAction->setChecked(!pHeader->isSectionHidden(nColumn));
            connect(pAction, &QAction::toggled, pHeader, [pHeader, nColumn](bool bChecked) { pHeader->setSectionHidden(nColumn, !bChecked); });
        }
        menu.exec(pHeader->mapToGlobal(pos));
    });
    connect(m_pAllBranches, &QCheckBox::toggled, this, [this, sRepoKey](bool bChecked)
    {
        QSettings().setValue(QStringLiteral("allBranches/") + sRepoKey, bChecked);
        Reload();
    });
    connect(m_pWholeProject, &QCheckBox::toggled, this, [this, sRepoKey](bool bChecked)
    {
        QSettings().setValue(QStringLiteral("wholeProject/") + sRepoKey, bChecked);
        Reload();
    });
    for (QAction *pAction : {m_pFirstParent, m_pNoMerges, m_pFollowRenames})
    {
        connect(pAction, &QAction::toggled, this, &CLogDialog::Reload);
    }
    for (QAction *pAction : {pTags, pLocal, pRemote})
    {
        connect(pAction, &QAction::toggled, this, updateLabels);
    }
    connect(pButtons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    new QShortcut(QKeySequence(Qt::Key_F5), this, this, &CLogDialog::Reload);

    Reload();
}

CLogDialog::~CLogDialog()
{
    QSettings settings;
    settings.setValue("geometry", saveGeometry());
    settings.setValue("splitter", m_pSplitter->saveState());
}

// The path arguments of git log: the paths of the dialog, or none for the whole project.
QStringList CLogDialog::PathArgs() const
{
    if ( m_pWholeProject->isChecked() )
    {
        return {};
    }
    return m_paths;
}

// The revisions of the log: "All Branches" and the walk behavior.
QStringList CLogDialog::WalkArgs() const
{
    QStringList args;
    if ( m_pAllBranches->isChecked() )
    {
        args << "--all";
    }
    if ( m_pFirstParent->isChecked() )
    {
        args << "--first-parent";
    }
    if ( m_pNoMerges->isChecked() )
    {
        args << "--no-merges";
    }
    if ( m_pFollowRenames->isEnabled() && m_pFollowRenames->isChecked() )
    {
        args << "--follow";
    }
    return args;
}

void CLogDialog::ShowStatistics()
{
    // The statistics cover the revisions that the list shows, as in TortoiseGit.
    QSet<QByteArray> hashes;
    const bool bFiltered = m_filter.IsActive();
    const int nRows = bFiltered ? m_filter.rowCount() : m_model.rowCount();
    for (int nRow = 0; nRow < nRows; ++nRow)
    {
        const int nSourceRow = bFiltered ? m_filter.mapToSource(m_filter.index(nRow, 0)).row() : nRow;
        hashes.insert(m_model.Commit(nSourceRow).m_hash);
    }
    CStatisticsDialog dialog(m_sTop, WalkArgs(), PathArgs(), hashes, *this);
    dialog.exec();
}

// TortoiseGit keeps the width of the graph column that the user sets. Without it, the column is as wide as the lanes of the
// rows on the screen need: a few lanes, also when an old part of a large history has many lanes.
void CLogDialog::UpdateGraphWidth()
{
    if ( m_nGraphWidth > 0 || m_pList->horizontalHeader()->isSectionHidden(CLogModel::COL_GRAPH) )
    {
        return;
    }
    // With a graph, the list shows the model itself: the filter hides the graph. A list shorter than the view has no row at its bottom.
    const int nFirst = std::max(0, m_pList->rowAt(0));
    const int nBottom = m_pList->rowAt(m_pList->viewport()->height() - 1);
    const int nLast = nBottom < 0 ? m_model.rowCount() - 1 : nBottom;
    int nLanes = 1;
    for (int nRow = nFirst; nRow <= nLast; ++nRow)
    {
        nLanes = std::max(nLanes, int(m_model.Commit(nRow).m_graph.m_nLanes));
    }
    // The column keeps at least the width of its title.
    SetGraphWidth(std::max(nLanes * CGraphDelegate::LaneWidth() + 8, m_pList->horizontalHeader()->sectionSizeHint(CLogModel::COL_GRAPH)));
}

void CLogDialog::SetGraphWidth(int nWidth)
{
    const QScopedValueRollback guard(m_bSetGraphWidth, true);
    m_pList->horizontalHeader()->resizeSection(CLogModel::COL_GRAPH, nWidth);
}

void CLogDialog::Reload()
{
    git_util::Stop(m_logProc);
    m_flushTimer.stop();
    m_logBuffer.clear();
    m_model.Clear(m_pFirstParent->isChecked());
    UpdateGraphWidth();

    QStringList args = QStringList{"log", "--date-order", "--decorate=full", CLogModel::Format()} + WalkArgs();
    const QStringList pathArgs = PathArgs();
    if ( !pathArgs.isEmpty() )
    {
        // The parents of a commit are then the parents on the history of the path, so the graph lines meet.
        args << "--parents";
    }
    args << "--" << pathArgs;

    // The date range of the new revisions is not known before the end of the load.
    for (QDateEdit *pEdit : {m_pFrom, m_pTo})
    {
        pEdit->setProperty("fullRange", QDate());
        pEdit->setEnabled(false);
    }

    m_loadTime.start();
    git_util::Start(m_logProc, m_sTop, args);
    ApplyFilter();
}

void CLogDialog::OnLogOutput()
{
    m_logBuffer += m_logProc.readAllStandardOutput();
    // The first revisions show at once, the others in parts.
    if ( m_model.rowCount() == 0 )
    {
        FlushLog();
        return;
    }
    if ( !m_flushTimer.isActive() )
    {
        m_flushTimer.start();
    }
}

void CLogDialog::FlushLog()
{
    m_logBuffer += m_logProc.readAllStandardOutput();
    const qsizetype nEnd = m_logBuffer.lastIndexOf('\x1e');
    if ( nEnd < 0 )
    {
        return;
    }
    const bool bFirst = m_model.rowCount() == 0;
    m_model.Append(m_logBuffer.left(nEnd + 1));
    m_logBuffer.remove(0, nEnd + 1);

    QAbstractItemModel *pViewModel = m_pList->model();
    if ( bFirst && pViewModel->rowCount() > 0 )
    {
        m_pList->setCurrentIndex(pViewModel->index(0, CLogModel::COL_MESSAGE));
    }
    UpdateStatus();
}

void CLogDialog::OnLogFinished(int nExitCode, QProcess::ExitStatus nExitStatus)
{
    // Reload() stopped the command: its output is for the old list.
    if ( nExitStatus != QProcess::NormalExit )
    {
        return;
    }
    m_flushTimer.stop();
    FlushLog();
    m_nLoadMs = m_loadTime.elapsed();
    if ( nExitCode != 0 )
    {
        m_pStatus->setText(QString::fromUtf8(m_logProc.readAllStandardError()).trimmed());
        return;
    }

    // As in TortoiseGit, "From" and "To" show the dates of the oldest and the newest revision.
    if ( m_model.rowCount() > 0 )
    {
        qint64 nOldest = m_model.Commit(0).m_nTime;
        qint64 nNewest = nOldest;
        for (int nRow = 1; nRow < m_model.rowCount(); ++nRow)
        {
            nOldest = std::min(nOldest, m_model.Commit(nRow).m_nTime);
            nNewest = std::max(nNewest, m_model.Commit(nRow).m_nTime);
        }
        const QSignalBlocker fromBlocker(m_pFrom);
        const QSignalBlocker toBlocker(m_pTo);
        m_pFrom->setDate(QDateTime::fromSecsSinceEpoch(nOldest).date());
        m_pTo->setDate(QDateTime::fromSecsSinceEpoch(nNewest).date());
        for (QDateEdit *pEdit : {m_pFrom, m_pTo})
        {
            pEdit->setProperty("fullRange", pEdit->date());
            pEdit->setEnabled(true);
        }
    }
    UpdateStatus();
}

void CLogDialog::UpdateStatus()
{
    const int nTotal = m_model.rowCount();
    QString sText = m_pList->model() == &m_filter ? tr("Showing %1 of %2 revisions").arg(m_filter.rowCount()).arg(nTotal)
                                                  : tr("Showing %1 revisions").arg(nTotal);
    if ( m_logProc.state() != QProcess::NotRunning )
    {
        sText += tr(", loading...");
    }
    else
    {
        sText += tr(", loaded in %1 s").arg(m_nLoadMs / 1000.0, 0, 'f', 2);
    }
    m_pStatus->setText(sText);
}

void CLogDialog::ApplyFilter()
{
    // The dates are a limit only when the user changed them: before the end of the load, and with the full range
    // of the revisions, there is no limit.
    const auto limit = [](const QDateEdit &edit)
    {
        const QDate full = edit.property("fullRange").toDate();
        return full.isValid() && edit.date() != full ? edit.date() : QDate();
    };
    const QDate from = limit(*m_pFrom);
    const QDate to = limit(*m_pTo);
    m_filter.SetText(m_pSearch->text());
    m_filter.SetRange(from, to);
    const bool bFiltered = m_filter.IsActive();
    SetViewModel(bFiltered ? static_cast<QAbstractItemModel &>(m_filter) : m_model);
    // As in TortoiseGit, a list with gaps has no graph. Without merges or with renames, the graph lines do not meet.
    m_pList->horizontalHeader()->setSectionHidden(CLogModel::COL_GRAPH, bFiltered || m_pNoMerges->isChecked() || (m_pFollowRenames->isEnabled() && m_pFollowRenames->isChecked()));
    UpdateStatus();
}

// The list shows the model itself, which is faster, or the filter.
void CLogDialog::SetViewModel(QAbstractItemModel &model)
{
    if ( m_pList->model() == &model )
    {
        return;
    }
    const QByteArray headerState = m_pList->horizontalHeader()->saveState();
    QItemSelectionModel *pOldSelection = m_pList->selectionModel();
    m_pList->setModel(&model);
    delete pOldSelection;
    {
        // The widths come back as they were: no width by hand of the graph column.
        const QScopedValueRollback guard(m_bSetGraphWidth, true);
        m_pList->horizontalHeader()->restoreState(headerState);
    }
    connect(m_pList->selectionModel(), &QItemSelectionModel::currentChanged, this, &CLogDialog::OnCurrentChanged);
    if ( model.rowCount() > 0 )
    {
        m_pList->setCurrentIndex(model.index(0, CLogModel::COL_MESSAGE));
    }
}

// The hashes of the selected revisions, the newest first.
QStringList CLogDialog::SelectedHashes() const
{
    QModelIndexList rows = m_pList->selectionModel()->selectedRows(CLogModel::COL_MESSAGE);
    std::sort(rows.begin(), rows.end());
    QStringList hashes;
    for (const QModelIndex &index : rows)
    {
        hashes << QString::fromLatin1(CommitOf(index).m_hash);
    }
    return hashes;
}

void CLogDialog::OnCurrentChanged()
{
    m_detailsTimer.start();
}

void CLogDialog::LoadDetails()
{
    git_util::Stop(m_messageProc);
    git_util::Stop(m_nameStatusProc);
    git_util::Stop(m_numstatProc);
    m_pMessage->clear();
    m_pFiles->clear();
    const QModelIndex index = m_pList->currentIndex();
    // A filter can leave no revision.
    if ( !index.isValid() )
    {
        return;
    }
    m_detailsHash = CommitOf(index).m_hash;
    const QString sHash = QString::fromLatin1(m_detailsHash);
    git_util::Start(m_messageProc, m_sTop, {"show", "-s", "--date=format:%Y-%m-%d %H:%M:%S",
        "--format=SHA-1: %H%nAuthor: %an <%ae>%nDate: %ad%nCommitter: %cn <%ce>%nParents: %P%n%n%B", sHash});
    // A merge shows its changes against its first parent.
    git_util::Start(m_nameStatusProc, m_sTop, {"show", "--format=", "--name-status", "-z", "-M", "--diff-merges=first-parent", sHash});
}

void CLogDialog::OnNameStatusFinished(int /*nExitCode*/, QProcess::ExitStatus nExitStatus)
{
    if ( nExitStatus != QProcess::NormalExit )
    {
        return;
    }
    const QPalette::ColorRole nGray = QPalette::PlaceholderText;
    for (const CStatusEntry &entry : git_util::ParseNameStatus(m_nameStatusProc.readAllStandardOutput()))
    {
        const QString sExtension = QFileInfo(entry.m_sPath).suffix();
        auto *pItem = new QTreeWidgetItem(m_pFiles);
        pItem->setText(FILE_PATH, entry.m_sPath);
        pItem->setText(FILE_EXTENSION, sExtension.isEmpty() ? sExtension : QLatin1Char('.') + sExtension);
        pItem->setText(FILE_STATUS, file_status::Text(entry.m_nStatus));
        pItem->setData(FILE_PATH, ROLE_GIT_PATHS, entry.m_gitPaths);
        // As in TortoiseGit, a file outside the path of the log is gray.
        const QStringList pathArgs = PathArgs();
        const bool bRelated = pathArgs.isEmpty() || std::any_of(pathArgs.cbegin(), pathArgs.cend(), [&entry](const QString &sPath)
        {
            return entry.m_sPath == sPath || entry.m_sPath.startsWith(sPath + QLatin1Char('/'));
        });
        for (int nColumn = FILE_PATH; nColumn <= FILE_LINES_REMOVED; ++nColumn)
        {
            pItem->setForeground(nColumn, bRelated ? file_status::Brush(entry.m_nStatus) : palette().brush(nGray));
        }
    }
    git_util::Start(m_numstatProc, m_sTop, {"show", "--format=", "--numstat", "-z", "-M", "--diff-merges=first-parent", QString::fromLatin1(m_detailsHash)});
}

void CLogDialog::OnNumstatFinished(int /*nExitCode*/, QProcess::ExitStatus nExitStatus)
{
    if ( nExitStatus != QProcess::NormalExit )
    {
        return;
    }
    const QHash<QString, CLineCount> counts = git_util::ParseNumstat(m_numstatProc.readAllStandardOutput());
    for (int i = 0; i < m_pFiles->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *pItem = m_pFiles->topLevelItem(i);
        const auto itCount = counts.constFind(pItem->text(FILE_PATH));
        if ( itCount == counts.constEnd() )
        {
            continue;
        }
        pItem->setData(FILE_LINES_ADDED, Qt::DisplayRole, itCount->m_added);
        pItem->setData(FILE_LINES_REMOVED, Qt::DisplayRole, itCount->m_removed);
    }
}

void CLogDialog::ShowDiff(const QString &sTitle, const QStringList &args)
{
    const CGitOutput diff = git_util::Run(m_sTop, args);
    if ( !diff.m_bOk )
    {
        QMessageBox::critical(this, sTitle, diff.m_sError);
        return;
    }
    if ( diff.m_output.isEmpty() )
    {
        QMessageBox::information(this, sTitle, tr("No differences."));
        return;
    }
    diff_window::Show(tr("%1 - Diff").arg(sTitle), QString::fromUtf8(diff.m_output), *this);
}

void CLogDialog::CompareWithBase(const QTreeWidgetItem &item)
{
    // The base is the first parent, as in the list of changed files; a renamed file has its old path there.
    // The diff window shows an empty side for a revision that does not have the file: an added file, a deleted file, a root commit.
    const QStringList gitPaths = item.data(FILE_PATH, ROLE_GIT_PATHS).toStringList();
    const QString sHash = QString::fromLatin1(m_detailsHash);
    diff_dialog::Start(m_sTop, sHash + QStringLiteral("^:") + gitPaths.last(), sHash + QLatin1Char(':') + gitPaths.first());
}

void CLogDialog::RunAndReload(const QString &sQuestion, const QList<QStringList> &commands)
{
    if ( !sQuestion.isEmpty() && QMessageBox::question(this, windowTitle(), sQuestion) != QMessageBox::Yes )
    {
        return;
    }
    CRunDialog runDialog(m_sTop, commands, *this);
    runDialog.exec();
    Reload();
}

void CLogDialog::OnRevisionMenu(const QPoint &pos)
{
    const QStringList hashes = SelectedHashes();
    // A click below the last revision.
    if ( hashes.isEmpty() )
    {
        return;
    }

    QMenu menu(this);
    const QString sHash = hashes.first();
    const QString sShort = sHash.left(10);
    if ( hashes.size() == 1 )
    {
        const QModelIndex selected = m_pList->selectionModel()->selectedRows(CLogModel::COL_MESSAGE).first();
        // A merge is reverted or picked against its first parent.
        const QStringList mainline = CommitOf(selected).m_nParents > 1 ? QStringList{"-m", "1"} : QStringList();
        const QString sBranch = git_util::Text(m_sTop, {"branch", "--show-current"});

        menu.addAction(tr("Compare with working tree"), this, [this, sHash, sShort] { ShowDiff(sShort, QStringList{"diff", sHash, "--"} + PathArgs()); });
        menu.addAction(tr("Show changes as unified diff"), this, [this, sHash, sShort]
        {
            ShowDiff(sShort, {"show", "--format=", "-M", "--diff-merges=first-parent", sHash});
        });
        // As in TortoiseGit: the Repository Browser at the revision.
        menu.addAction(tr("Browse repository"), this, [this, sHash]
        {
            QProcess::startDetached(QCoreApplication::applicationDirPath() + QStringLiteral("/git-repobrowser-dialog"), {m_sTop, sHash});
        });
        menu.addSeparator();
        menu.addAction(tr("Reset \"%1\" to this...").arg(sBranch.isEmpty() ? QStringLiteral("HEAD") : sBranch), this, [this, sHash, sShort]
        {
            const QStringList types {tr("Soft: keep the index and the work tree"), tr("Mixed: reset the index, keep the work tree"),
                tr("Hard: reset the index and the work tree; local changes are lost")};
            bool bOk = false;
            const QString sType = QInputDialog::getItem(this, tr("Reset"), tr("Reset type:"), types, 1, false, &bOk);
            if ( !bOk )
            {
                return;
            }
            static const char *const options[] = {"--soft", "--mixed", "--hard"};
            const int nType = int(types.indexOf(sType));
            RunAndReload(nType == 2 ? tr("A hard reset discards all local changes. Do you want to reset to %1?").arg(sShort) : QString(),
                {{"reset", QString::fromLatin1(options[nType]), sHash}});
        });
        menu.addAction(tr("Switch/Checkout to this..."), this, [this, sHash]
        {
            // The switch dialog of TortoiseGit, with the revision as the commit.
            CSwitchDialog dialog(m_sTop, QDir::toNativeSeparators(m_sTop), sHash);
            dialog.setParent(this, Qt::Dialog);
            if ( dialog.exec() == QDialog::Accepted )
            {
                Reload();
            }
        });
        menu.addAction(tr("Create Branch at this version..."), this, [this, sHash]
        {
            // The Create Branch dialog of TortoiseGit, with the revision as the base.
            CCreateBranchTagDialog dialog(ENewRef::Branch, m_sTop, QDir::toNativeSeparators(m_sTop), sHash);
            dialog.setParent(this, Qt::Dialog);
            if ( dialog.exec() == QDialog::Accepted )
            {
                Reload();
            }
        });
        menu.addAction(tr("Create Tag at this version..."), this, [this, sHash]
        {
            // The Create Tag dialog of TortoiseGit, with the revision as the base.
            CCreateBranchTagDialog dialog(ENewRef::Tag, m_sTop, QDir::toNativeSeparators(m_sTop), sHash);
            dialog.setParent(this, Qt::Dialog);
            if ( dialog.exec() == QDialog::Accepted )
            {
                Reload();
            }
        });
        menu.addAction(tr("Revert change by this commit"), this, [this, sHash, sShort, mainline]
        {
            RunAndReload(tr("Do you want to revert the changes of %1 with a new commit?").arg(sShort), {QStringList{"revert", "--no-edit"} + mainline + QStringList{sHash}});
        });
        menu.addAction(tr("Cherry Pick this commit"), this, [this, sHash, sShort, mainline]
        {
            RunAndReload(tr("Do you want to cherry pick %1 into the current branch?").arg(sShort), {QStringList{"cherry-pick"} + mainline + QStringList{sHash}});
        });
        menu.addSeparator();
        menu.addAction(tr("Copy SHA-1 to clipboard"), this, [sHash] { QGuiApplication::clipboard()->setText(sHash); });
        menu.addAction(tr("Copy log message to clipboard"), this, [this, sHash]
        {
            QGuiApplication::clipboard()->setText(git_util::Text(m_sTop, {"show", "-s", "--format=%B", sHash}));
        });
        menu.addAction(tr("Copy to clipboard"), this, [this] { QGuiApplication::clipboard()->setText(m_pMessage->toPlainText()); });
    }
    else
    {
        if ( hashes.size() == 2 )
        {
            // The list has the newest revision first: the diff goes from the older to the newer one.
            menu.addAction(tr("Compare revisions"), this, [this, hashes]
            {
                ShowDiff(hashes[1].left(10) + QStringLiteral("..") + hashes[0].left(10), QStringList{"diff", hashes[1], hashes[0], "--"} + PathArgs());
            });
            menu.addSeparator();
        }
        menu.addAction(tr("Copy SHA-1 to clipboard"), this, [hashes] { QGuiApplication::clipboard()->setText(hashes.join(QLatin1Char('\n'))); });
    }
    menu.exec(m_pList->viewport()->mapToGlobal(pos));
}

void CLogDialog::OnFileMenu(const QPoint &pos)
{
    const QList<QTreeWidgetItem *> items = m_pFiles->selectedItems();
    // A click below the last file.
    if ( items.isEmpty() )
    {
        return;
    }
    QStringList gitPaths;
    QStringList paths;
    for (const QTreeWidgetItem *pItem : items)
    {
        gitPaths += pItem->data(FILE_PATH, ROLE_GIT_PATHS).toStringList();
        paths << pItem->text(FILE_PATH);
    }
    const QString sHash = QString::fromLatin1(m_detailsHash);
    const QString sTitle = items.size() == 1 ? paths.first() : tr("%1 files").arg(items.size());
    const QString sFile = QDir(m_sTop).absoluteFilePath(paths.first());

    QMenu menu(this);
    // As in TortoiseGit, "Compare with base" is the first item, in bold: the action of a double-click.
    QAction *pCompare = menu.addAction(tr("Compare with base"), this, [this, items]
    {
        for (const QTreeWidgetItem *pItem : items)
        {
            CompareWithBase(*pItem);
        }
    });
    menu.setDefaultAction(pCompare);
    // Not each style draws the default action in bold.
    QFont boldFont = pCompare->font();
    boldFont.setBold(true);
    pCompare->setFont(boldFont);
    menu.addAction(tr("Show changes as unified diff"), this, [this, sTitle, sHash, gitPaths]
    {
        ShowDiff(sTitle, QStringList{"show", "--format=", "-M", "--diff-merges=first-parent", sHash, "--"} + gitPaths);
    });
    // As in TortoiseGit, the diff window for each file: the file of the revision and the file of the working tree.
    menu.addAction(tr("Compare with working tree"), this, [this, items, sHash]
    {
        for (const QTreeWidgetItem *pItem : items)
        {
            const QString sPath = pItem->data(FILE_PATH, ROLE_GIT_PATHS).toStringList().first();
            diff_dialog::Start(m_sTop, sHash + QLatin1Char(':') + sPath, QDir(m_sTop).absoluteFilePath(sPath));
        }
    });
    menu.addSeparator();
    menu.addAction(tr("Show log"), this, [sFile] { QProcess::startDetached(QCoreApplication::applicationFilePath(), {sFile}); })->setEnabled(items.size() == 1);
    // As in TortoiseGit: the blame of the file in this revision. A deleted file has no lines in the revision.
    menu.addAction(tr("Blame..."), this, [sFile, sHash]
    {
        QProcess::startDetached(QCoreApplication::applicationDirPath() + QStringLiteral("/git-blame-dialog"), {sFile, sHash});
    })->setEnabled(items.size() == 1 && items.first()->text(FILE_STATUS) != file_status::Text(EFileStatus::Deleted));
    menu.addAction(tr("Open"), this, [sFile] { QDesktopServices::openUrl(QUrl::fromLocalFile(sFile)); })
        ->setEnabled(items.size() == 1 && QFileInfo::exists(sFile));
    menu.addAction(tr("Copy paths to clipboard"), this, [paths] { QGuiApplication::clipboard()->setText(paths.join(QLatin1Char('\n'))); });
    menu.exec(m_pFiles->viewport()->mapToGlobal(pos));
}
