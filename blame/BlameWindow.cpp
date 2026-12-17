#include "BlameWindow.h"

#include <algorithm>

#include <KSyntaxHighlighting/Definition>
#include <KSyntaxHighlighting/Repository>
#include <KSyntaxHighlighting/SyntaxHighlighter>
#include <KSyntaxHighlighting/Theme>

#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QToolBar>
#include <QToolTip>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "BlameView.h"
#include "CreateBranchTagDialog.h"
#include "DiffFile.h"
#include "SwitchDialog.h"
#include "diff_dialog.h"
#include "diff_window.h"
#include "file_status.h"
#include "git_util.h"

// "Detect moved or copied lines" of TortoiseGitBlame, in the order of its menu.
enum
{
    DETECT_DISABLED,
    DETECT_WITHIN_FILE,
    DETECT_MODIFIED_FILES,
    DETECT_FILE_CREATION,
    DETECT_EXISTING_FILES
};

// The columns of the log pane, as the log list of TortoiseGitBlame.
enum
{
    LOG_ID,
    LOG_HASH,
    LOG_MESSAGE,
    LOG_AUTHOR,
    LOG_DATE
};

// The tooltip of TortoiseGitBlame shows about 15 lines of the message body; a line longer than 70 characters counts more.
static constexpr int TIP_BODY_LINES = 15;
static constexpr int TIP_LINE_LENGTH = 70;
static constexpr int TIP_MAX_LENGTH = 8000;

// The definitions of KSyntaxHighlighting: their files are read once, and a definition needs its repository.
static KSyntaxHighlighting::Repository &SyntaxRepository()
{
    static KSyntaxHighlighting::Repository repository;
    return repository;
}

static void SetClipboard(const QString &sText)
{
    QGuiApplication::clipboard()->setText(sText);
}

CBlameWindow::CBlameWindow(const QString &sTop, const QString &sPath, const QString &sRevision, int nLine)
    : m_sTop(sTop)
    , m_sPath(sPath)
    , m_sRevision(sRevision)
{
    setWindowTitle(tr("%1:%2 - Blame").arg(sPath, sRevision));
    m_pView = new CBlameView(*this);
    setCentralWidget(m_pView);
    m_pHighlighter = new KSyntaxHighlighting::SyntaxHighlighter(m_pView->document());
    const bool bDark = palette().color(QPalette::Base).lightness() < 128;
    m_pHighlighter->setTheme(SyntaxRepository().defaultTheme(bDark ? KSyntaxHighlighting::Repository::DarkTheme : KSyntaxHighlighting::Repository::LightTheme));

    m_pLog = new QTreeWidget;
    m_pLog->setHeaderLabels({tr("ID"), tr("SHA-1"), tr("Message"), tr("Author"), tr("Date")});
    m_pLog->setRootIsDecorated(false);
    m_pLog->setUniformRowHeights(true);
    m_pLog->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_pLog->setContextMenuPolicy(Qt::CustomContextMenu);
    // The subject takes the free width.
    m_pLog->header()->setStretchLastSection(false);
    m_pLog->header()->setSectionResizeMode(LOG_MESSAGE, QHeaderView::Stretch);
    auto *pLogDock = new QDockWidget(tr("Git Log"), this);
    pLogDock->setObjectName(QStringLiteral("logDock"));
    pLogDock->setWidget(m_pLog);
    addDockWidget(Qt::BottomDockWidgetArea, pLogDock);

    m_pInfo = new QTreeWidget;
    m_pInfo->setColumnCount(2);
    m_pInfo->setHeaderHidden(true);
    m_pInfo->setContextMenuPolicy(Qt::CustomContextMenu);
    auto *pInfoDock = new QDockWidget(tr("Commit Info"), this);
    pInfoDock->setObjectName(QStringLiteral("infoDock"));
    pInfoDock->setWidget(m_pInfo);
    addDockWidget(Qt::RightDockWidgetArea, pInfoDock);

    m_pStatus = new QLabel;
    m_pEncoding = new QLabel;
    statusBar()->addWidget(m_pStatus, 1);
    statusBar()->addPermanentWidget(m_pEncoding);

    CreateMenus(*pLogDock, *pInfoDock);
    CreateFindDialog();

    const QSettings settings;
    resize(1100, 800);
    restoreGeometry(settings.value(QStringLiteral("geometry")).toByteArray());
    restoreState(settings.value(QStringLiteral("state")).toByteArray());

    connect(&m_blameProc, &QProcess::finished, this, &CBlameWindow::OnBlameFinished);
    connect(&m_logProc, &QProcess::finished, this, &CBlameWindow::OnLogFinished);
    connect(m_pView, &CBlameView::lineClicked, this, &CBlameWindow::OnLineClicked);
    connect(m_pView, &CBlameView::lineMenu, this, &CBlameWindow::OnLineMenu);
    connect(m_pView, &CBlameView::lineHovered, this, [this](int nLine, const QPoint &globalPos)
    {
        // Plain text: the e-mail address in "<" and ">" is not a tag.
        QToolTip::showText(globalPos, QStringLiteral("<p style='white-space:pre'>%1</p>").arg(TipText(nLine).toHtmlEscaped()), m_pView);
    });
    connect(m_pLog, &QTreeWidget::itemSelectionChanged, this, &CBlameWindow::OnLogSelectionChanged);
    connect(m_pLog, &QTreeWidget::customContextMenuRequested, this, &CBlameWindow::OnLogMenu);
    connect(m_pInfo, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint &pos)
    {
        const QTreeWidgetItem *pItem = m_pInfo->itemAt(pos);
        // A group row has no value.
        if ( pItem == nullptr || pItem->text(1).isEmpty() )
        {
            return;
        }
        QMenu menu(this);
        menu.addAction(tr("Cop&y"), this, [pItem] { SetClipboard(pItem->text(1)); });
        menu.exec(m_pInfo->viewport()->mapToGlobal(pos));
    });

    UpdateColumns();
    m_pView->SetColorByAge(m_pColorByAge->isChecked());
    m_pView->setLineWrapMode(m_pWrap->isChecked() ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
    if ( m_pSyntax->isChecked() )
    {
        m_pHighlighter->setDefinition(SyntaxRepository().definitionForFileName(m_sPath));
    }
    UpdateLogOptions();
    // After the window shows: a binary file or an error of git closes it.
    QMetaObject::invokeMethod(this, [this, nLine] { Load(nLine - 1, false); }, Qt::QueuedConnection);
}

CBlameWindow::~CBlameWindow()
{
    QSettings settings;
    settings.setValue(QStringLiteral("geometry"), saveGeometry());
    settings.setValue(QStringLiteral("state"), saveState());
    // A git command that still runs must not call the slots of the window while its members are destroyed.
    for (QProcess *pProc : {&m_blameProc, &m_logProc})
    {
        pProc->disconnect(this);
        git_util::Stop(*pProc);
    }
}

QAction &CBlameWindow::AddCheckAction(QMenu &menu, const QString &sText, const QString &sKey, bool bDefault)
{
    QAction &action = *menu.addAction(sText);
    action.setCheckable(true);
    action.setChecked(QSettings().value(sKey, bDefault).toBool());
    connect(&action, &QAction::toggled, this, [sKey](bool bChecked) { QSettings().setValue(sKey, bChecked); });
    return action;
}

void CBlameWindow::CreateMenus(QDockWidget &logDock, QDockWidget &infoDock)
{
    QMenu *pFile = menuBar()->addMenu(tr("&File"));
    QAction *pOpen = pFile->addAction(QIcon::fromTheme(QStringLiteral("document-open")), tr("&Open..."), this, [this]
    {
        const QString sFile = QFileDialog::getOpenFileName(this, tr("Open"), QDir(m_sTop).absoluteFilePath(QFileInfo(m_sPath).path()));
        // Cancel gives no file.
        if ( sFile.isEmpty() )
        {
            return;
        }
        // As in TortoiseGitBlame, the blame of another file is at HEAD.
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {sFile});
        close();
    });
    pOpen->setShortcut(QKeySequence::Open);
    pFile->addSeparator();
    pFile->addAction(tr("E&xit"), this, &QWidget::close)->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Q), QKeySequence(Qt::Key_Escape)});

    QMenu *pEdit = menuBar()->addMenu(tr("&Edit"));
    QAction *pCopy = pEdit->addAction(QIcon::fromTheme(QStringLiteral("edit-copy")), tr("&Copy"), this, [this]
    {
        // As in TortoiseGitBlame, Copy copies from the part with the focus.
        if ( m_pLog->hasFocus() )
        {
            SetClipboard(FullData(SelectedLogHashes(), true));
            return;
        }
        if ( m_pInfo->hasFocus() )
        {
            if ( const QTreeWidgetItem *pItem = m_pInfo->currentItem() )
            {
                SetClipboard(pItem->text(1));
            }
            return;
        }
        m_pView->copy();
    });
    pCopy->setShortcuts({QKeySequence::Copy, QKeySequence(Qt::CTRL | Qt::Key_Insert)});
    pEdit->addSeparator();
    pEdit->addAction(QIcon::fromTheme(QStringLiteral("edit-find")), tr("&Find..."), this, [this]
    {
        const QString sSelected = m_pView->textCursor().selectedText();
        if ( !sSelected.isEmpty() && !sSelected.contains(QChar::ParagraphSeparator) )
        {
            m_pFindText->setText(sSelected);
        }
        m_pFindText->selectAll();
        m_pFindDialog->show();
        m_pFindDialog->raise();
        m_pFindDialog->activateWindow();
    })->setShortcut(QKeySequence::Find);
    pEdit->addAction(tr("&Go to..."), this, &CBlameWindow::GoToLine)->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_G));
    auto *pFindNext = new QAction(this);
    pFindNext->setShortcut(QKeySequence(Qt::Key_F3));
    connect(pFindNext, &QAction::triggered, this, [this] { Find(true); });
    auto *pFindPrevious = new QAction(this);
    pFindPrevious->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F3));
    connect(pFindPrevious, &QAction::triggered, this, [this] { Find(false); });
    addActions({pFindNext, pFindPrevious});

    QMenu *pView = menuBar()->addMenu(tr("&View"));
    QAction *pNext = pView->addAction(QIcon::fromTheme(QStringLiteral("go-down")), tr("Next"), this, [this] { ShowChange(true); });
    pNext->setToolTip(tr("Show next change of selected commit"));
    QAction *pPrevious = pView->addAction(QIcon::fromTheme(QStringLiteral("go-up")), tr("Previous"), this, [this] { ShowChange(false); });
    pPrevious->setToolTip(tr("Show previous change of selected commit"));
    pView->addSeparator();
    QToolBar *pToolBar = addToolBar(tr("Standard"));
    pToolBar->setObjectName(QStringLiteral("toolBar"));
    pToolBar->addAction(pOpen);
    pToolBar->addSeparator();
    pToolBar->addAction(pPrevious);
    pToolBar->addAction(pNext);
    pToolBar->addSeparator();
    pToolBar->addAction(pCopy);
    pView->addAction(pToolBar->toggleViewAction());
    pView->addAction(logDock.toggleViewAction());
    pView->addAction(infoDock.toggleViewAction());
    QAction *pStatusBar = pView->addAction(tr("&Status Bar"));
    pStatusBar->setCheckable(true);
    pStatusBar->setChecked(true);
    connect(pStatusBar, &QAction::toggled, statusBar(), &QWidget::setVisible);
    pView->addSeparator();

    m_pLogId = &AddCheckAction(*pView, tr("Show log ID instead of SHA-1"), QStringLiteral("ShowLogID"), false);
    m_pAuthor = &AddCheckAction(*pView, tr("Show author"), QStringLiteral("ShowAuthor"), true);
    m_pDate = &AddCheckAction(*pView, tr("Show date"), QStringLiteral("ShowDate"), false);
    m_pFileName = &AddCheckAction(*pView, tr("Show file name"), QStringLiteral("ShowFilename"), false);
    m_pOrigLine = &AddCheckAction(*pView, tr("Show original line number"), QStringLiteral("ShowOriginalLineNumber"), false);
    for (QAction *pAction : {m_pLogId, m_pAuthor, m_pDate, m_pFileName, m_pOrigLine})
    {
        connect(pAction, &QAction::toggled, this, &CBlameWindow::UpdateColumns);
    }
    pView->addSeparator();

    // The options that change the blame or the log run git again and keep the first visible line, as in TortoiseGitBlame.
    QMenu *pDetect = pView->addMenu(tr("&Detect moved or copied lines"));
    m_pDetect = new QActionGroup(this);
    const int nDetect = QSettings().value(QStringLiteral("DetectMovedOrCopiedLines"), DETECT_DISABLED).toInt();
    const QString detectTexts[] = {tr("&Disabled"), tr("&Within file"), tr("From &modified files"), tr("At file &creation"), tr("From &existing files")};
    for (int i = 0; i < 5; ++i)
    {
        QAction *pAction = pDetect->addAction(detectTexts[i]);
        pAction->setCheckable(true);
        pAction->setData(i);
        pAction->setChecked(i == nDetect);
        m_pDetect->addAction(pAction);
    }
    connect(m_pDetect, &QActionGroup::triggered, this, [this](QAction *pAction)
    {
        QSettings().setValue(QStringLiteral("DetectMovedOrCopiedLines"), pAction->data());
        UpdateLogOptions();
        Load(m_pView->FirstVisibleLine(), true);
    });
    m_pIgnoreWhitespace = &AddCheckAction(*pView, tr("&Ignore whitespace"), QStringLiteral("IgnoreWhitespace"), false);
    m_pCompleteLog = &AddCheckAction(*pView, tr("Show com&plete log"), QStringLiteral("ShowCompleteLog"), true);
    m_pFollowRenames = &AddCheckAction(*pView, tr("&Follow renames"), QStringLiteral("FollowRenames"), false);
    m_pFirstParent = &AddCheckAction(*pView, tr("Only consider first parents on blame"), QStringLiteral("OnlyFirstParent"), false);
    for (QAction *pAction : {m_pIgnoreWhitespace, m_pCompleteLog, m_pFollowRenames, m_pFirstParent})
    {
        connect(pAction, &QAction::triggered, this, [this]
        {
            UpdateLogOptions();
            Load(m_pView->FirstVisibleLine(), true);
        });
    }
    pView->addSeparator();
    m_pColorByAge = &AddCheckAction(*pView, tr("Color by age, &continuous"), QStringLiteral("ColorAge"), true);
    connect(m_pColorByAge, &QAction::toggled, m_pView, &CBlameView::SetColorByAge);
    m_pSyntax = &AddCheckAction(*pView, tr("Enable syntax highlighting"), QStringLiteral("EnableLexer"), true);
    connect(m_pSyntax, &QAction::toggled, this, [this](bool bChecked)
    {
        m_pHighlighter->setDefinition(bChecked ? SyntaxRepository().definitionForFileName(m_sPath) : KSyntaxHighlighting::Definition());
    });
    m_pWrap = &AddCheckAction(*pView, tr("&Wrap long lines"), QStringLiteral("WrapLongLines"), false);
    connect(m_pWrap, &QAction::toggled, this, [this](bool bChecked)
    {
        m_pView->setLineWrapMode(bChecked ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
    });
}

void CBlameWindow::CreateFindDialog()
{
    const QSettings settings;
    m_pFindDialog = new QDialog(this);
    m_pFindDialog->setWindowTitle(tr("Find"));
    m_pFindText = new QLineEdit(settings.value(QStringLiteral("FindString")).toString());
    m_pMatchCase = new QCheckBox(tr("Match &case"));
    m_pMatchCase->setChecked(settings.value(QStringLiteral("FindMatchCase"), false).toBool());
    m_pFindUp = new QRadioButton(tr("&Up"));
    auto *pDown = new QRadioButton(tr("&Down"));
    pDown->setChecked(true);
    auto *pDirection = new QGroupBox(tr("Direction"));
    auto *pDirectionLayout = new QHBoxLayout(pDirection);
    pDirectionLayout->addWidget(m_pFindUp);
    pDirectionLayout->addWidget(pDown);
    auto *pFindNext = new QPushButton(tr("&Find Next"));
    pFindNext->setDefault(true);
    auto *pCancel = new QPushButton(tr("Cancel"));
    auto *pGrid = new QGridLayout(m_pFindDialog);
    pGrid->addWidget(new QLabel(tr("Fi&nd what:")), 0, 0);
    pGrid->addWidget(m_pFindText, 0, 1, 1, 2);
    pGrid->addWidget(pFindNext, 0, 3);
    pGrid->addWidget(m_pMatchCase, 1, 0, 1, 2, Qt::AlignBottom);
    pGrid->addWidget(pDirection, 1, 2);
    pGrid->addWidget(pCancel, 1, 3, Qt::AlignTop);
    connect(pFindNext, &QPushButton::clicked, this, [this] { Find(!m_pFindUp->isChecked()); });
    connect(pCancel, &QPushButton::clicked, m_pFindDialog, &QDialog::reject);
    // The frame around the found line shows only while the find dialog is open.
    connect(m_pFindDialog, &QDialog::finished, this, [this] { m_pView->SetFoundLine(-1); });
}

// As in TortoiseGitBlame, "Show complete log" works only without the detection of lines from other files and without
// "Only consider first parents"; "Follow renames" only with the complete log.
void CBlameWindow::UpdateLogOptions()
{
    const int nDetect = m_pDetect->checkedAction()->data().toInt();
    m_pCompleteLog->setEnabled(nDetect <= DETECT_WITHIN_FILE && !m_pFirstParent->isChecked());
    m_pFollowRenames->setEnabled(CompleteLog());
}

bool CBlameWindow::CompleteLog() const
{
    return m_pCompleteLog->isEnabled() && m_pCompleteLog->isChecked();
}

void CBlameWindow::Load(int nLine, bool bTop)
{
    for (QProcess *pProc : {&m_blameProc, &m_logProc})
    {
        const QSignalBlocker blocker(pProc);
        git_util::Stop(*pProc);
    }
    m_nShowLine = nLine;
    m_bShowTop = bTop;
    m_bBlameDone = false;
    m_bLogDone = false;
    m_pStatus->setText(tr("Please wait: git reads the blame..."));

    const CDiffFile file = diff_file::Load(m_sTop, m_sRevision + QLatin1Char(':') + m_sPath);
    if ( file.m_bBinary )
    {
        QMessageBox::warning(this, windowTitle(), tr("\"%1\" is a binary file.").arg(m_sPath));
        close();
        return;
    }
    m_lines = file.m_lines;
    m_sEncoding = file.m_sEncoding;

    QStringList args {"-c", "core.quotePath=false", "blame", "-p"};
    switch ( m_pDetect->checkedAction()->data().toInt() )
    {
    case DETECT_WITHIN_FILE:
        args << "-M20";
        break;
    case DETECT_MODIFIED_FILES:
        args << "-C40";
        break;
    case DETECT_FILE_CREATION:
        args << "-C" << "-C40";
        break;
    case DETECT_EXISTING_FILES:
        args << "-C" << "-C" << "-C40";
        break;
    }
    if ( m_pIgnoreWhitespace->isChecked() )
    {
        args << "-w";
    }
    if ( m_pFirstParent->isChecked() )
    {
        // "git blame -S" takes the parents from the file: each commit of the first-parent chain has only the next one.
        const QStringList chain = git_util::Lines(m_sTop, {"rev-list", "--first-parent", "--end-of-options", m_sRevision, "--"});
        // The file stays open from the first load with this option: git reads it by its name.
        if ( !m_firstParents.isOpen() )
        {
            m_firstParents.open();
        }
        m_firstParents.resize(0);
        for (qsizetype i = 0; i < chain.size(); ++i)
        {
            m_firstParents.write((i + 1 < chain.size() ? chain[i] + QLatin1Char(' ') + chain[i + 1] : chain[i]).toLatin1() + '\n');
        }
        m_firstParents.flush();
        args << "-S" << m_firstParents.fileName();
    }
    args << m_sRevision << "--" << m_sPath;
    git_util::Start(m_blameProc, m_sTop, args);

    if ( CompleteLog() )
    {
        QStringList logArgs {"log", "-z", "--format=" + CLogEntry::Format()};
        if ( m_pFollowRenames->isEnabled() && m_pFollowRenames->isChecked() )
        {
            logArgs << "--follow";
        }
        git_util::Start(m_logProc, m_sTop, logArgs + QStringList{"--end-of-options", m_sRevision, "--", m_sPath});
    }
}

void CBlameWindow::OnBlameFinished(int nExitCode)
{
    if ( nExitCode != 0 || m_blameProc.exitStatus() != QProcess::NormalExit )
    {
        QMessageBox::critical(this, tr("Blame error"), QString::fromUtf8(m_blameProc.readAllStandardError()).trimmed());
        close();
        return;
    }
    m_blame = CBlameData::Parse(m_blameProc.readAllStandardOutput());
    m_bBlameDone = true;
    // Without the complete log, the log pane has the commits of the blame, the newest first.
    if ( !CompleteLog() )
    {
        git_util::Start(m_logProc, m_sTop, {"log", "--no-walk", "-z", "--format=" + CLogEntry::Format(), "--stdin"});
        QStringList hashes;
        for (const CBlameCommit &commit : std::as_const(m_blame.m_commits))
        {
            hashes << commit.m_sHash;
        }
        m_logProc.write(hashes.join(QLatin1Char('\n')).toLatin1() + '\n');
        m_logProc.closeWriteChannel();
    }
    ShowLoaded();
}

void CBlameWindow::OnLogFinished(int nExitCode)
{
    // A log that git cannot read gives an empty log pane: the blame shows without the colours by age.
    m_log = nExitCode == 0 ? CLogEntry::Parse(m_logProc.readAllStandardOutput()) : QList<CLogEntry>();
    m_bLogDone = true;
    ShowLoaded();
}

void CBlameWindow::ShowLoaded()
{
    if ( !m_bBlameDone || !m_bLogDone )
    {
        return;
    }
    m_logIndex.clear();
    for (qsizetype i = 0; i < m_log.size(); ++i)
    {
        m_logIndex.insert(m_log[i].m_sHash, int(i));
    }
    m_blameIndex.clear();
    for (qsizetype i = 0; i < m_blame.m_commits.size(); ++i)
    {
        CBlameCommit &commit = m_blame.m_commits[i];
        commit.m_nLogIndex = m_logIndex.value(commit.m_sHash, -1);
        m_blameIndex.insert(commit.m_sHash, int(i));
    }
    m_pView->SetBlame(m_lines, m_blame, int(m_log.size()));

    {
        const QSignalBlocker blocker(m_pLog);
        m_pLog->clear();
        QList<QTreeWidgetItem *> items;
        for (qsizetype i = 0; i < m_log.size(); ++i)
        {
            const CLogEntry &entry = m_log[i];
            // The ID of TortoiseGit: 1 for the oldest revision.
            items << new QTreeWidgetItem({QString::number(m_log.size() - i), entry.m_sHash, entry.m_sSubject, entry.m_sAuthor, DateText(entry.m_nAuthorTime)});
        }
        m_pLog->addTopLevelItems(items);
        for (int nColumn : {LOG_ID, LOG_HASH, LOG_AUTHOR, LOG_DATE})
        {
            m_pLog->resizeColumnToContents(nColumn);
        }
    }
    m_pInfo->clear();
    m_pStatus->setText(tr("%1 lines, %2 revisions in the log").arg(m_lines.size()).arg(m_log.size()));
    m_pEncoding->setText(m_sEncoding);
    if ( m_lines.isEmpty() )
    {
        return;
    }
    const int nLine = std::clamp(m_nShowLine, 0, int(m_lines.size()) - 1);
    if ( m_bShowTop )
    {
        m_pView->ScrollToLine(nLine);
        return;
    }
    m_pView->GoToLine(nLine, false);
}

void CBlameWindow::UpdateColumns()
{
    m_pView->SetColumns({m_pLogId->isChecked(), m_pAuthor->isChecked(), m_pDate->isChecked(), m_pFileName->isChecked(), m_pOrigLine->isChecked()});
}

const CLogEntry &CBlameWindow::Entry(const QString &sHash)
{
    const auto logIt = m_logIndex.constFind(sHash);
    if ( logIt != m_logIndex.constEnd() )
    {
        return m_log[logIt.value()];
    }
    auto it = m_otherCommits.find(sHash);
    if ( it == m_otherCommits.end() )
    {
        const QList<CLogEntry> entries = CLogEntry::Parse(git_util::Run(m_sTop, {"log", "-1", "-z", "--format=" + CLogEntry::Format(), "--end-of-options", sHash}).m_output);
        it = m_otherCommits.insert(sHash, entries.value(0));
    }
    return it.value();
}

QString CBlameWindow::DateText(qint64 nTime) const
{
    return QDateTime::fromSecsSinceEpoch(nTime).toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

QString CBlameWindow::TipText(int nLine)
{
    const CBlameLine &line = m_blame.m_lines[nLine];
    const CBlameCommit &commit = m_blame.m_commits[line.m_nCommit];
    const CLogEntry entry = Entry(commit.m_sHash);
    QStringList lines {tr("Revision: %1").arg(commit.m_sHash)};
    if ( line.m_sPath != m_sPath )
    {
        lines << tr("Filename: %1").arg(line.m_sPath);
    }
    lines << tr("Author: %1 <%2>").arg(commit.m_sAuthor, commit.m_sAuthorMail)
          << tr("Date: %1").arg(DateText(commit.m_nAuthorTime))
          << tr("Message:") << commit.m_sSummary;
    if ( !entry.m_sBody.isEmpty() )
    {
        lines << QString();
        int nShown = 0;
        for (const QString &sBodyLine : entry.m_sBody.split(QLatin1Char('\n')))
        {
            nShown += std::max<int>(1, int((sBodyLine.size() + TIP_LINE_LENGTH - 1) / TIP_LINE_LENGTH));
            if ( nShown > TIP_BODY_LINES )
            {
                lines << QStringLiteral("...");
                break;
            }
            lines << sBodyLine;
        }
    }
    const QString sTip = lines.join(QLatin1Char('\n'));
    return sTip.size() > TIP_MAX_LENGTH ? sTip.left(TIP_MAX_LENGTH) + QStringLiteral("...") : sTip;
}

QString CBlameWindow::FullData(const QStringList &hashes, bool bPaths)
{
    QStringList texts;
    for (const QString &sHash : hashes)
    {
        const CLogEntry entry = Entry(sHash);
        QString sText = tr("Revision: %1\nAuthor: %2 <%3>\nDate: %4\nMessage:\n%5")
                            .arg(entry.m_sHash, entry.m_sAuthor, entry.m_sAuthorMail, DateText(entry.m_nAuthorTime),
                                 entry.m_sBody.isEmpty() ? entry.m_sSubject : entry.m_sSubject + QStringLiteral("\n\n") + entry.m_sBody);
        if ( bPaths )
        {
            sText += QStringLiteral("\n----");
            const QByteArray output = git_util::Run(m_sTop, {"show", "--format=", "--name-status", "-z", "-M", "--diff-merges=first-parent", "--end-of-options", sHash}).m_output;
            for (const CStatusEntry &status : git_util::ParseNameStatus(output))
            {
                sText += QStringLiteral("\n%1: %2").arg(file_status::Text(status.m_nStatus), status.m_sPath);
                if ( status.m_gitPaths.size() > 1 )
                {
                    sText += tr(" (from %1)").arg(status.m_gitPaths[1]);
                }
            }
        }
        texts << sText;
    }
    return texts.join(QStringLiteral("\n\n"));
}

void CBlameWindow::SelectCommits(const QSet<int> &commits, int nScrollCommit)
{
    m_pView->SetSelected(commits);
    {
        const QSignalBlocker blocker(m_pLog);
        m_pLog->clearSelection();
        for (const int nCommit : commits)
        {
            const int nIndex = m_blame.m_commits[nCommit].m_nLogIndex;
            if ( nIndex >= 0 )
            {
                m_pLog->topLevelItem(nIndex)->setSelected(true);
            }
        }
        const int nScrollIndex = m_blame.m_commits[nScrollCommit].m_nLogIndex;
        if ( nScrollIndex >= 0 )
        {
            m_pLog->scrollToItem(m_pLog->topLevelItem(nScrollIndex));
        }
    }
    ShowCommitInfo();
}

// A click selects the commit of the line; a second click on the only selected commit turns the selection off, and Ctrl+click
// adds or removes a commit, as in TortoiseGitBlame.
void CBlameWindow::OnLineClicked(int nLine, bool bControl)
{
    const int nCommit = m_blame.m_lines[nLine].m_nCommit;
    QSet<int> commits = m_pView->Selected();
    if ( bControl )
    {
        if ( !commits.remove(nCommit) )
        {
            commits.insert(nCommit);
        }
    }
    else if ( commits.size() == 1 && commits.contains(nCommit) )
    {
        commits.clear();
    }
    else
    {
        commits = {nCommit};
    }
    SelectCommits(commits, nCommit);
}

void CBlameWindow::OnLineMenu(int nLine, const QPoint &globalPos)
{
    const CBlameLine line = m_blame.m_lines[nLine];
    if ( !m_pView->Selected().contains(line.m_nCommit) )
    {
        SelectCommits({line.m_nCommit}, line.m_nCommit);
    }
    const CBlameCommit commit = m_blame.m_commits[line.m_nCommit];
    QList<const CBlameCommit *> selected;
    for (const int nCommit : m_pView->Selected())
    {
        selected << &m_blame.m_commits[nCommit];
    }
    std::sort(selected.begin(), selected.end(), [](const CBlameCommit *pA, const CBlameCommit *pB) { return pA->m_nLogIndex < pB->m_nLogIndex; });
    QStringList hashes;
    for (const CBlameCommit *pCommit : std::as_const(selected))
    {
        hashes << pCommit->m_sHash;
    }

    QMenu menu(this);
    // git names the parent and the path that it compared for the line; a root commit has none.
    if ( !commit.m_sPrevious.isEmpty() )
    {
        menu.addAction(QIcon::fromTheme(QStringLiteral("view-history")), tr("Blame previous revision"), this, [this, commit, line]
        {
            StartBlame(commit.m_sPreviousPath, commit.m_sPrevious, line.m_nOrigLine);
        });
        menu.addAction(QIcon::fromTheme(QStringLiteral("vcs-diff")), tr("Compare with previous revision"), this, [this, commit, line]
        {
            diff_dialog::Start(m_sTop, commit.m_sPrevious + QLatin1Char(':') + commit.m_sPreviousPath, commit.m_sHash + QLatin1Char(':') + line.m_sPath);
        });
    }
    menu.addAction(QIcon::fromTheme(QStringLiteral("view-history")), tr("Show log"), this, &CBlameWindow::ShowLog);
    menu.addSeparator();
    menu.addAction(tr("Copy SHA-1 to clipboard"), this, [hashes] { SetClipboard(hashes.join(QLatin1Char('\n'))); });
    menu.addAction(tr("Copy log to clipboard"), this, [this, hashes] { SetClipboard(FullData(hashes, true)); });
    menu.exec(globalPos);
}

void CBlameWindow::OnLogSelectionChanged()
{
    const QSet<int> before = m_pView->Selected();
    QSet<int> commits;
    int nNew = -1;
    for (const QString &sHash : SelectedLogHashes())
    {
        const int nCommit = m_blameIndex.value(sHash, -1);
        // A revision of the complete log without lines in the blame.
        if ( nCommit < 0 )
        {
            continue;
        }
        commits.insert(nCommit);
        nNew = nNew < 0 && !before.contains(nCommit) ? nCommit : nNew;
    }
    m_pView->SetSelected(commits);
    // A revision that was not selected before: the text shows its first line.
    if ( nNew >= 0 )
    {
        const auto it = std::find_if(m_blame.m_lines.cbegin(), m_blame.m_lines.cend(), [nNew](const CBlameLine &line) { return line.m_nCommit == nNew; });
        m_pView->GoToLine(int(it - m_blame.m_lines.cbegin()), false);
    }
    ShowCommitInfo();
}

void CBlameWindow::OnLogMenu(const QPoint &pos)
{
    const QStringList hashes = SelectedLogHashes();
    // A click below the last revision.
    if ( hashes.isEmpty() )
    {
        return;
    }
    const QString sHash = hashes.first();
    const CLogEntry entry = Entry(sHash);
    // The path of the file in the revision and in its parent: git names them for a commit of the blame.
    const int nCommit = m_blameIndex.value(sHash, -1);
    QString sPath = m_sPath;
    QString sParent = entry.m_parents.value(0);
    QString sParentPath = m_sPath;
    if ( nCommit >= 0 )
    {
        const auto it = std::find_if(m_blame.m_lines.cbegin(), m_blame.m_lines.cend(), [nCommit](const CBlameLine &line) { return line.m_nCommit == nCommit; });
        sPath = it->m_sPath;
        const CBlameCommit &commit = m_blame.m_commits[nCommit];
        sParent = commit.m_sPrevious.isEmpty() ? sParent : commit.m_sPrevious;
        sParentPath = commit.m_sPrevious.isEmpty() ? sPath : commit.m_sPreviousPath;
    }

    QMenu menu(this);
    if ( hashes.size() == 1 )
    {
        if ( !sParent.isEmpty() )
        {
            menu.addAction(QIcon::fromTheme(QStringLiteral("view-history")), tr("Blame previous revision"), this, [this, sParent, sParentPath]
            {
                StartBlame(sParentPath, sParent, 1);
            });
        }
        menu.addAction(tr("Show changes as &unified diff"), this, [this, sHash]
        {
            const CGitOutput diff = git_util::Run(m_sTop, {"show", "--format=", "-M", "--diff-merges=first-parent", "--end-of-options", sHash});
            if ( !diff.m_bOk )
            {
                QMessageBox::critical(this, windowTitle(), diff.m_sError);
                return;
            }
            diff_window::Show(sHash.left(8), QString::fromUtf8(diff.m_output), *this);
        });
        if ( !sParent.isEmpty() )
        {
            menu.addAction(QIcon::fromTheme(QStringLiteral("vcs-diff")), tr("&Compare with previous revision"), this, [this, sHash, sPath, sParent, sParentPath]
            {
                diff_dialog::Start(m_sTop, sParent + QLatin1Char(':') + sParentPath, sHash + QLatin1Char(':') + sPath);
            });
        }
        menu.addSeparator();
        menu.addAction(QIcon::fromTheme(QStringLiteral("view-history")), tr("Show log..."), this, &CBlameWindow::ShowLog);
        menu.addAction(tr("&Browse repository"), this, [this, sHash]
        {
            QProcess::startDetached(QCoreApplication::applicationDirPath() + QStringLiteral("/git-repobrowser-dialog"), {m_sTop, sHash});
        });
        menu.addSeparator();
        const QString sTitlePath = QDir(m_sTop).absoluteFilePath(m_sPath);
        menu.addAction(tr("Sw&itch/Checkout to this..."), this, [this, sHash, sTitlePath]
        {
            CSwitchDialog dialog(m_sTop, sTitlePath, sHash);
            dialog.setParent(this, Qt::Dialog);
            dialog.exec();
        });
        menu.addAction(tr("Create Br&anch at this version..."), this, [this, sHash, sTitlePath]
        {
            CCreateBranchTagDialog dialog(ENewRef::Branch, m_sTop, sTitlePath, sHash);
            dialog.setParent(this, Qt::Dialog);
            dialog.exec();
        });
        menu.addAction(tr("Create &Tag at this version..."), this, [this, sHash, sTitlePath]
        {
            CCreateBranchTagDialog dialog(ENewRef::Tag, m_sTop, sTitlePath, sHash);
            dialog.setParent(this, Qt::Dialog);
            dialog.exec();
        });
        menu.addSeparator();
    }
    QMenu *pCopy = menu.addMenu(QIcon::fromTheme(QStringLiteral("edit-copy")), tr("Copy to clipboard"));
    pCopy->addAction(tr("Full data"), this, [this, hashes] { SetClipboard(FullData(hashes, true)); });
    pCopy->addAction(tr("Full commit data without changed paths"), this, [this, hashes] { SetClipboard(FullData(hashes, false)); });
    pCopy->addAction(tr("SHA-1"), this, [hashes] { SetClipboard(hashes.join(QLatin1Char('\n'))); });
    auto copyEach = [this, hashes](const std::function<QString(const CLogEntry &)> &text)
    {
        QStringList texts;
        for (const QString &sEach : hashes)
        {
            texts << text(Entry(sEach));
        }
        SetClipboard(texts.join(QLatin1Char('\n')));
    };
    pCopy->addAction(tr("Authors (full)"), this, [copyEach] { copyEach([](const CLogEntry &each) { return QStringLiteral("%1 <%2>").arg(each.m_sAuthor, each.m_sAuthorMail); }); });
    pCopy->addAction(tr("Author names"), this, [copyEach] { copyEach([](const CLogEntry &each) { return each.m_sAuthor; }); });
    pCopy->addAction(tr("Author email addresses"), this, [copyEach] { copyEach([](const CLogEntry &each) { return each.m_sAuthorMail; }); });
    pCopy->addAction(tr("Subjects"), this, [copyEach] { copyEach([](const CLogEntry &each) { return each.m_sSubject; }); });
    pCopy->addAction(tr("Messages"), this, [copyEach]
    {
        copyEach([](const CLogEntry &each) { return each.m_sBody.isEmpty() ? each.m_sSubject : each.m_sSubject + QStringLiteral("\n\n") + each.m_sBody; });
    });
    menu.exec(m_pLog->viewport()->mapToGlobal(pos));
}

// The commit information of TortoiseGitBlame shows one revision: the one revision of the log pane, or the one selected commit.
void CBlameWindow::ShowCommitInfo()
{
    m_pInfo->clear();
    const QStringList logHashes = SelectedLogHashes();
    QString sHash;
    if ( logHashes.size() == 1 )
    {
        sHash = logHashes.first();
    }
    else if ( logHashes.isEmpty() && m_pView->Selected().size() == 1 )
    {
        sHash = m_blame.m_commits[*m_pView->Selected().cbegin()].m_sHash;
    }
    if ( sHash.isEmpty() )
    {
        return;
    }
    const CLogEntry entry = Entry(sHash);
    const QString sDateFormat = QStringLiteral("yyyy-MM-dd HH:mm");
    auto *pBasic = new QTreeWidgetItem(m_pInfo, {tr("Basic Info")});
    const std::pair<QString, QString> rows[] = {
        {tr("SHA-1"), entry.m_sHash},
        {tr("Author"), entry.m_sAuthor},
        {tr("Date"), QDateTime::fromSecsSinceEpoch(entry.m_nAuthorTime).toString(sDateFormat)},
        {tr("Email"), entry.m_sAuthorMail},
        {tr("Commit Name"), entry.m_sCommitter},
        {tr("Commit Email"), entry.m_sCommitterMail},
        {tr("Commit Date"), QDateTime::fromSecsSinceEpoch(entry.m_nCommitTime).toString(sDateFormat)},
        {tr("Subject"), entry.m_sSubject},
        {tr("Body"), entry.m_sBody}};
    for (const auto &[sName, sValue] : rows)
    {
        auto *pItem = new QTreeWidgetItem(pBasic, {sName, sValue});
        pItem->setToolTip(1, sValue);
    }
    auto *pParents = new QTreeWidgetItem(m_pInfo, {tr("Parent(s)")});
    for (qsizetype i = 0; i < entry.m_parents.size(); ++i)
    {
        const QString &sParent = entry.m_parents[i];
        const QString sSubject = Entry(sParent).m_sSubject;
        auto *pItem = new QTreeWidgetItem(pParents, {sParent.left(8), sSubject});
        pItem->setToolTip(1, QStringLiteral("%1 - %2\n%3").arg(i).arg(sParent, sSubject));
    }
    for (QTreeWidgetItem *pGroup : {pBasic, pParents})
    {
        QFont font = pGroup->font(0);
        font.setBold(true);
        pGroup->setFont(0, font);
    }
    m_pInfo->expandAll();
    m_pInfo->resizeColumnToContents(0);
}

QStringList CBlameWindow::SelectedLogHashes() const
{
    QStringList hashes;
    for (int i = 0; i < m_pLog->topLevelItemCount(); ++i)
    {
        if ( m_pLog->topLevelItem(i)->isSelected() )
        {
            hashes << m_pLog->topLevelItem(i)->text(LOG_HASH);
        }
    }
    return hashes;
}

// "Next" and "Previous" of TortoiseGitBlame: the next lines of the selected commits after the lines that are at the top now.
void CBlameWindow::ShowChange(bool bNext)
{
    const QSet<int> &commits = m_pView->Selected();
    const int nLines = int(m_blame.m_lines.size());
    auto isSelected = [&](int i) { return commits.contains(m_blame.m_lines[i].m_nCommit); };
    int i = m_pView->FirstVisibleLine();
    if ( bNext )
    {
        while ( i < nLines && isSelected(i) )
        {
            ++i;
        }
        while ( i < nLines && !isSelected(i) )
        {
            ++i;
        }
        if ( i < nLines )
        {
            m_pView->ScrollToLine(i);
        }
        return;
    }
    while ( i >= 0 && isSelected(i) )
    {
        --i;
    }
    while ( i >= 0 && !isSelected(i) )
    {
        --i;
    }
    if ( i < 0 )
    {
        return;
    }
    // "Previous" goes to the first line of the lines.
    while ( i > 0 && isSelected(i - 1) )
    {
        --i;
    }
    m_pView->ScrollToLine(i);
}

// The search of TortoiseGitBlame: the author or the text of a line, from the line of the caret, round the end of the file.
void CBlameWindow::Find(bool bNext)
{
    const QString sText = m_pFindText->text();
    if ( sText.isEmpty() )
    {
        m_pFindDialog->show();
        return;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("FindString"), sText);
    settings.setValue(QStringLiteral("FindMatchCase"), m_pMatchCase->isChecked());
    const Qt::CaseSensitivity nCase = m_pMatchCase->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
    const int nLines = int(m_lines.size());
    const int nStart = m_pView->textCursor().blockNumber();
    for (int k = 1; k <= nLines; ++k)
    {
        const int i = ((nStart + (bNext ? k : -k)) % nLines + nLines) % nLines;
        if ( m_blame.m_commits[m_blame.m_lines[i].m_nCommit].m_sAuthor.contains(sText, nCase) || m_lines[i].contains(sText, nCase) )
        {
            m_pView->GoToLine(i, true);
            m_pView->SetFoundLine(m_pFindDialog->isVisible() ? i : -1);
            return;
        }
    }
    QMessageBox::information(m_pFindDialog->isVisible() ? static_cast<QWidget *>(m_pFindDialog) : this, tr("Find"), tr("\"%1\" not found").arg(sText));
}

void CBlameWindow::GoToLine()
{
    // An empty file has no lines.
    if ( m_lines.isEmpty() )
    {
        return;
    }
    bool bOk = false;
    const int nLine = QInputDialog::getInt(this, tr("Go to line"), tr("Line:"), m_pView->textCursor().blockNumber() + 1, 1, int(m_lines.size()), 1, &bOk);
    if ( bOk )
    {
        m_pView->GoToLine(nLine - 1, false);
    }
}

void CBlameWindow::StartBlame(const QString &sPath, const QString &sRevision, int nLine) const
{
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {QDir(m_sTop).absoluteFilePath(sPath), sRevision, QString::number(nLine)});
}

void CBlameWindow::ShowLog() const
{
    QProcess::startDetached(QCoreApplication::applicationDirPath() + QStringLiteral("/git-log-dialog"), {QDir(m_sTop).absoluteFilePath(m_sPath)});
}
