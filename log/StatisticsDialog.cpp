#include "StatisticsDialog.h"

#include <algorithm>
#include <numeric>

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QToolButton>
#include <QVBoxLayout>

#include "git_util.h"

// The graph types of TortoiseGit, in the order of its list.
enum
{
    GRAPH_NUMBERS,
    GRAPH_COMMITS_BY_DATE,
    GRAPH_COMMITS_BY_AUTHOR,
    GRAPH_AUTHORSHIP,
    GRAPH_LINES_ALL_BY_DATE,
    GRAPH_LINES_MODIFIED_BY_DATE
};

// TortoiseGit limits the number of authors that the graphs show one by one.
static constexpr int MAX_AUTHORS = 250;

static QList<double> ToDoubles(const QList<int> &values)
{
    return QList<double>(values.cbegin(), values.cend());
}

// The graphs from the file changes need the output of "git log --numstat", which takes long for a large history.
static void SetFileGraphsEnabled(QComboBox &graphType, bool bEnabled)
{
    QStandardItemModel &model = *qobject_cast<QStandardItemModel *>(graphType.model());
    for (int nType : {GRAPH_AUTHORSHIP, GRAPH_LINES_ALL_BY_DATE, GRAPH_LINES_MODIFIED_BY_DATE})
    {
        model.item(nType)->setEnabled(bEnabled);
    }
}

CStatisticsDialog::CStatisticsDialog(const QString &sTop, const QStringList &revisionArgs, const QStringList &paths, const QSet<QByteArray> &hashes, QWidget &parent)
    : QDialog(&parent)
    , m_sTop(sTop)
    , m_revisionArgs(revisionArgs)
    , m_paths(paths)
    , m_hashes(hashes)
{
    setWindowTitle(tr("%1 - Statistics").arg(QDir::toNativeSeparators(sTop)));
    const QSettings settings;

    auto *pMenuBar = new QMenuBar(this);
    m_pSaveGraph = pMenuBar->addMenu(tr("&File"))->addAction(tr("&Save graph as..."), this, &CStatisticsDialog::SaveGraph);

    m_pGraphType = new QComboBox;
    m_pGraphType->addItems({tr("Statistics"), tr("Commits by date"), tr("Commits by author"), tr("Percent of authorship"),
                            tr("Changed lines including added/deleted files by date"), tr("Changed lines not including added/deleted files by date")});
    SetFileGraphsEnabled(*m_pGraphType, false);
    auto *pTypeRow = new QHBoxLayout;
    pTypeRow->addWidget(new QLabel(tr("Graph type:")));
    pTypeRow->addStretch();
    pTypeRow->addWidget(m_pGraphType);

    m_pPages = new QStackedWidget;
    m_pPages->setFrameShape(QFrame::StyledPanel);
    m_pPages->addWidget(&CreateNumbersPage());
    m_pChart = new CStatChart(*m_pPages);
    m_pPages->addWidget(m_pChart);
    m_pProgress = new QLabel;

    m_pCaseSensitive = new QCheckBox(tr("Authors case sensitive"));
    m_pCommitterNames = new QCheckBox(tr("Use committer names"));
    m_pCommitDates = new QCheckBox(tr("Use commit dates"));
    m_pSortByCount = new QCheckBox(tr("Sort by commit count"));
    m_pCaseSensitive->setChecked(settings.value(QStringLiteral("statistics/caseSensitive"), true).toBool());
    m_pCommitterNames->setChecked(settings.value(QStringLiteral("statistics/committerNames"), false).toBool());
    m_pCommitDates->setChecked(settings.value(QStringLiteral("statistics/commitDates"), true).toBool());
    m_pSortByCount->setChecked(settings.value(QStringLiteral("statistics/sortByCount"), true).toBool());
    auto *pOptions = new QVBoxLayout;
    for (QCheckBox *pBox : {m_pCaseSensitive, m_pCommitterNames, m_pCommitDates, m_pSortByCount})
    {
        pOptions->addWidget(pBox);
    }

    // The graph buttons of TortoiseGit, in the order of EChartStyle.
    const QString icons[5] = {QStringLiteral("office-chart-pie"), QStringLiteral("office-chart-line-stacked"), QStringLiteral("office-chart-line"),
                              QStringLiteral("office-chart-bar-stacked"), QStringLiteral("office-chart-bar")};
    const QString tips[5] = {tr("Pie Graph"), tr("Stacked Line Graph"), tr("Line Graph"), tr("Stacked Bar Graph"), tr("Bar Graph")};
    auto *pStyles = new QButtonGroup(this);
    auto *pStyleRow = new QHBoxLayout;
    for (int i = 0; i < 5; ++i)
    {
        m_pStyleButtons[i] = new QToolButton;
        const QIcon icon = QIcon::fromTheme(icons[i]);
        m_pStyleButtons[i]->setIcon(icon);
        m_pStyleButtons[i]->setText(tips[i]);
        m_pStyleButtons[i]->setToolTip(tips[i]);
        // An icon theme without the chart icons (not Breeze): the buttons show their names.
        m_pStyleButtons[i]->setToolButtonStyle(icon.isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);
        m_pStyleButtons[i]->setCheckable(true);
        pStyles->addButton(m_pStyleButtons[i], i);
        pStyleRow->addWidget(m_pStyleButtons[i]);
    }
    auto *pOptionRow = new QHBoxLayout;
    pOptionRow->addLayout(pOptions);
    pOptionRow->addStretch();
    pOptionRow->addLayout(pStyleRow);
    pOptionRow->setAlignment(pStyleRow, Qt::AlignTop);

    m_pAuthorsLabel = new QLabel(tr("# authors shown individually:"));
    m_pAuthors = new QSlider(Qt::Horizontal);
    m_pAuthors->setPageStep(5);
    auto *pOk = new QPushButton(tr("OK"));
    pOk->setDefault(true);
    auto *pBottomRow = new QHBoxLayout;
    pBottomRow->addWidget(m_pAuthorsLabel);
    pBottomRow->addWidget(m_pAuthors, 1);
    pBottomRow->addSpacing(40);
    // Without the slider (the numbers page), the OK button keeps its size at the right side.
    pBottomRow->addStretch();
    pBottomRow->addWidget(pOk);

    auto *pLayout = new QVBoxLayout(this);
    pLayout->setMenuBar(pMenuBar);
    pLayout->addLayout(pTypeRow);
    pLayout->addWidget(m_pPages, 1);
    pLayout->addWidget(m_pProgress);
    pLayout->addLayout(pOptionRow);
    pLayout->addLayout(pBottomRow);

    connect(m_pGraphType, &QComboBox::currentIndexChanged, this, &CStatisticsDialog::OnGraphTypeChanged);
    connect(pStyles, &QButtonGroup::idClicked, this, [this](int nId)
    {
        m_nStyle = EChartStyle(nId);
        ShowGraph();
    });
    for (const auto &[pBox, sKey] : {std::pair(m_pCaseSensitive, QStringLiteral("statistics/caseSensitive")),
                                     std::pair(m_pCommitterNames, QStringLiteral("statistics/committerNames")),
                                     std::pair(m_pCommitDates, QStringLiteral("statistics/commitDates"))})
    {
        connect(pBox, &QCheckBox::toggled, this, [this, sKey](bool bChecked)
        {
            QSettings().setValue(sKey, bChecked);
            Recompute();
        });
    }
    connect(m_pSortByCount, &QCheckBox::toggled, this, [this](bool bChecked)
    {
        QSettings().setValue(QStringLiteral("statistics/sortByCount"), bChecked);
        ShowGraph();
    });
    connect(m_pAuthors, &QSlider::valueChanged, this, [this]
    {
        UpdateAuthorsTip();
        ShowGraph();
    });
    connect(pOk, &QPushButton::clicked, this, &QDialog::accept);
    connect(&m_logProc, &QProcess::finished, this, &CStatisticsDialog::OnLogFinished);
    connect(&m_numstatProc, &QProcess::readyReadStandardOutput, this, &CStatisticsDialog::OnNumstatOutput);
    connect(&m_numstatProc, &QProcess::finished, this, &CStatisticsDialog::OnNumstatFinished);

    resize(900, 680);
    restoreGeometry(settings.value(QStringLiteral("statistics/geometry")).toByteArray());
    // As in TortoiseGit: the graph type and the style of the last window.
    {
        const QSignalBlocker blocker(m_pGraphType);
        m_pGraphType->setCurrentIndex(std::clamp(settings.value(QStringLiteral("statistics/graphType"), GRAPH_NUMBERS).toInt(), 0, m_pGraphType->count() - 1));
    }
    OnGraphTypeChanged();
    const int nStyle = settings.value(QStringLiteral("statistics/style"), int(m_nStyle)).toInt();
    if ( nStyle >= 0 && nStyle < 5 && m_pStyleButtons[nStyle]->isEnabled() )
    {
        m_nStyle = EChartStyle(nStyle);
        ShowGraph();
    }
    m_pProgress->setText(tr("Please wait: git reads the revisions..."));
    // %aN and %cN: the names after .mailmap, as in TortoiseGit.
    git_util::Start(m_logProc, m_sTop, QStringList{"log", "--format=%x1e%H%x00%aN%x00%at%x00%cN%x00%ct"} + m_revisionArgs + QStringList{"--"} + m_paths);
}

CStatisticsDialog::~CStatisticsDialog()
{
    QSettings settings;
    settings.setValue(QStringLiteral("statistics/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("statistics/graphType"), m_pGraphType->currentIndex());
    settings.setValue(QStringLiteral("statistics/style"), int(m_nStyle));
    // A git command that still runs must not call the slots of the window while its members are destroyed.
    for (QProcess *pProc : {&m_logProc, &m_numstatProc})
    {
        pProc->disconnect(this);
        git_util::Stop(*pProc);
    }
}

QWidget &CStatisticsDialog::CreateNumbersPage()
{
    QWidget &page = *new QWidget;
    auto *pGrid = new QGridLayout(&page);
    auto valueLabel = []
    {
        auto *pLabel = new QLabel;
        pLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        return pLabel;
    };
    m_pUnitsTitle = new QLabel;
    m_pUnits = valueLabel();
    m_pAuthorCount = valueLabel();
    m_pCommitCount = valueLabel();
    m_pFileChanges = valueLabel();
    m_pLinesAll = valueLabel();
    m_pLinesModified = valueLabel();
    int nRow = 0;
    const std::pair<QLabel *, QLabel *> rows[] = {
        {m_pUnitsTitle, m_pUnits},
        {new QLabel(tr("Number of authors:")), m_pAuthorCount},
        {new QLabel(tr("Total commits analyzed:")), m_pCommitCount},
        {new QLabel(tr("Total file changes:")), m_pFileChanges},
        {new QLabel(tr("Total changed lines including added/deleted files:")), m_pLinesAll},
        {new QLabel(tr("Total changed lines not including added/deleted files:")), m_pLinesModified}};
    for (const auto &[pTitle, pValue] : rows)
    {
        pGrid->addWidget(pTitle, nRow, 0);
        pGrid->addWidget(pValue, nRow, 1, 1, 4);
        ++nRow;
    }
    pGrid->setRowMinimumHeight(nRow++, 12);
    const QString headers[3] = {tr("Average"), tr("Min"), tr("Max")};
    for (int nColumn = 0; nColumn < 3; ++nColumn)
    {
        QLabel *pHeader = valueLabel();
        pHeader->setText(headers[nColumn]);
        pGrid->addWidget(pHeader, nRow, 2 + nColumn);
    }
    ++nRow;
    m_pRowTitles[0] = new QLabel;
    m_pRowTitles[1] = new QLabel(tr("Most active author:"));
    m_pRowTitles[2] = new QLabel(tr("Least active author:"));
    m_pRowTitles[3] = new QLabel;
    for (int r = 0; r < 4; ++r)
    {
        pGrid->addWidget(m_pRowTitles[r], nRow, 0);
        m_pRowValues[r][0] = new QLabel;
        pGrid->addWidget(m_pRowValues[r][0], nRow, 1);
        for (int c = 1; c < 4; ++c)
        {
            m_pRowValues[r][c] = valueLabel();
            m_pRowValues[r][c]->setMinimumWidth(70);
            pGrid->addWidget(m_pRowValues[r][c], nRow, 1 + c);
        }
        ++nRow;
    }
    pGrid->setRowStretch(nRow, 1);
    pGrid->setColumnStretch(1, 1);
    return page;
}

void CStatisticsDialog::OnLogFinished(int nExitCode)
{
    if ( nExitCode != 0 )
    {
        m_pProgress->setText(QString::fromUtf8(m_logProc.readAllStandardError()).trimmed());
        return;
    }
    const QList<QByteArray> records = m_logProc.readAllStandardOutput().split('\x1e');
    // The output starts with the separator: the first part is empty.
    for (qsizetype i = 1; i < records.size(); ++i)
    {
        const QList<QByteArray> fields = records[i].trimmed().split('\0');
        // The statistics cover the revisions that the log shows, as in TortoiseGit: its filter can hide revisions.
        if ( !m_hashes.contains(fields[0]) )
        {
            continue;
        }
        CStatCommit commit;
        commit.m_sAuthor = QString::fromUtf8(fields[1]);
        commit.m_nAuthorTime = fields[2].toLongLong();
        commit.m_sCommitter = QString::fromUtf8(fields[3]);
        commit.m_nCommitTime = fields[4].toLongLong();
        m_index.insert(fields[0], m_commits.size());
        m_commits << commit;
    }
    Recompute();

    // The file changes and the changed lines come later: git needs the diff of each revision.
    m_progressTime.start();
    m_pProgress->setText(tr("Please wait: git reads the file changes..."));
    git_util::Start(m_numstatProc, m_sTop, QStringList{"log", "--format=%x1e%H", "--numstat", "--summary", "--no-renames"} + m_revisionArgs + QStringList{"--"} + m_paths);
}

void CStatisticsDialog::ReadNumstat(const QByteArray &records)
{
    for (const QByteArray &record : records.split('\x1e'))
    {
        const QList<QByteArray> lines = record.split('\n');
        // A revision that the log does not show, and the empty part before the first separator.
        const auto found = m_index.constFind(lines.first());
        if ( found == m_index.cend() )
        {
            continue;
        }
        CStatCommit &commit = m_commits[found.value()];
        QSet<QByteArray> addedOrDeleted;
        QList<std::pair<QByteArray, int>> changes;  // path and changed lines of each file
        for (const QByteArray &line : lines)
        {
            // " create mode 100644 <path>", " delete mode 100644 <path>"
            if ( line.startsWith(" create mode ") || line.startsWith(" delete mode ") )
            {
                const QByteArray rest = line.mid(13);
                addedOrDeleted.insert(rest.mid(rest.indexOf(' ') + 1));
                continue;
            }
            // "<added>\t<deleted>\t<path>"; the hash, the empty line and the other summary lines have no tabs.
            const QList<QByteArray> parts = line.split('\t');
            if ( parts.size() != 3 )
            {
                continue;
            }
            // A binary file has "-" for both counts, which gives 0 lines.
            changes << std::pair(parts[2], parts[0].toInt() + parts[1].toInt());
        }
        commit.m_nFileChanges = int(changes.size());
        for (const auto &[path, nLines] : changes)
        {
            commit.m_nLinesAll += nLines;
            commit.m_nLinesModified += addedOrDeleted.contains(path) ? 0 : nLines;
        }
        ++m_nNumstatCommits;
    }
}

void CStatisticsDialog::OnNumstatOutput()
{
    m_numstatBuffer += m_numstatProc.readAllStandardOutput();
    // The records before the last separator are complete.
    const qsizetype nLast = m_numstatBuffer.lastIndexOf('\x1e');
    if ( nLast <= 0 )
    {
        return;
    }
    ReadNumstat(m_numstatBuffer.left(nLast));
    m_numstatBuffer.remove(0, nLast);
    if ( m_progressTime.elapsed() > 250 )
    {
        m_progressTime.restart();
        m_pProgress->setText(tr("Please wait: git reads the file changes: %1 of %2 revisions").arg(m_nNumstatCommits).arg(m_commits.size()));
    }
}

void CStatisticsDialog::OnNumstatFinished(int nExitCode)
{
    if ( nExitCode != 0 )
    {
        m_pProgress->setText(QString::fromUtf8(m_numstatProc.readAllStandardError()).trimmed());
        return;
    }
    m_numstatBuffer += m_numstatProc.readAllStandardOutput();
    ReadNumstat(m_numstatBuffer);
    m_numstatBuffer.clear();
    m_bFileChanges = true;
    m_pProgress->clear();
    SetFileGraphsEnabled(*m_pGraphType, true);
    Recompute();
}

void CStatisticsDialog::Recompute()
{
    m_result = stat_data::Compute(m_commits, {m_pCaseSensitive->isChecked(), m_pCommitterNames->isChecked(), m_pCommitDates->isChecked()});
    // As in TortoiseGit, the slider starts with all authors.
    const int nMax = std::max(1, std::min(int(m_result.m_authors.size()), MAX_AUTHORS));
    {
        const QSignalBlocker blocker(m_pAuthors);
        m_pAuthors->setRange(1, nMax);
        m_pAuthors->setValue(nMax);
    }
    UpdateAuthorsTip();
    ShowNumbers();
    ShowGraph();
}

void CStatisticsDialog::ShowNumbers()
{
    const QString sUnit = stat_data::UnitName(m_result.m_nUnit);
    const qsizetype nUnits = m_result.m_unitLabels.size();
    const QString sWait = tr("Please wait...");
    m_pUnitsTitle->setText(tr("Number of %1").arg(sUnit));
    m_pUnits->setNum(int(nUnits));
    m_pAuthorCount->setNum(int(m_result.m_authors.size()));
    m_pCommitCount->setNum(int(m_commits.size()));
    m_pFileChanges->setText(m_bFileChanges ? QString::number(m_result.m_nFileChanges) : sWait);
    m_pLinesAll->setText(m_bFileChanges ? QString::number(m_result.m_nLinesAll) : sWait);
    m_pLinesModified->setText(m_bFileChanges ? QString::number(m_result.m_nLinesModified) : sWait);
    m_pRowTitles[0]->setText(tr("Commits each %1:").arg(sUnit));
    m_pRowTitles[3]->setText(tr("File changes each %1:").arg(sUnit));

    // The sums of all authors in each unit.
    QList<int> commits(nUnits, 0);
    QList<int> fileChanges(nUnits, 0);
    for (const QString &sAuthor : m_result.m_authors)
    {
        for (qsizetype u = 0; u < nUnits; ++u)
        {
            commits[u] += m_result.m_commitsByUnit[sAuthor][u];
            fileChanges[u] += m_result.m_fileChangesByUnit[sAuthor][u];
        }
    }
    // Average, minimum and maximum of the units. An empty log has no units.
    auto show = [nUnits](QLabel *const labels[4], const QString &sName, const QList<int> &values)
    {
        labels[0]->setText(sName);
        if ( values.isEmpty() )
        {
            for (int c = 1; c < 4; ++c)
            {
                labels[c]->clear();
            }
            return;
        }
        const auto [minimum, maximum] = std::minmax_element(values.cbegin(), values.cend());
        labels[1]->setNum(int(std::accumulate(values.cbegin(), values.cend(), 0LL) / nUnits));
        labels[2]->setNum(*minimum);
        labels[3]->setNum(*maximum);
    };
    const QString sMostActive = m_result.m_authors.isEmpty() ? QString() : m_result.m_authors.first();
    const QString sLeastActive = m_result.m_authors.isEmpty() ? QString() : m_result.m_authors.last();
    show(m_pRowValues[0], QString(), commits);
    show(m_pRowValues[1], sMostActive, m_result.m_commitsByUnit.value(sMostActive));
    show(m_pRowValues[2], sLeastActive, m_result.m_commitsByUnit.value(sLeastActive));
    show(m_pRowValues[3], m_bFileChanges ? QString() : sWait, m_bFileChanges ? fileChanges : QList<int>());
}

void CStatisticsDialog::OnGraphTypeChanged()
{
    // As in TortoiseGit: a graph by date starts with lines, a graph by author with bars, and a graph by author has no lines.
    const int nType = m_pGraphType->currentIndex();
    const bool bByDate = nType == GRAPH_COMMITS_BY_DATE || nType == GRAPH_LINES_ALL_BY_DATE || nType == GRAPH_LINES_MODIFIED_BY_DATE;
    m_nStyle = bByDate ? EChartStyle::Line : EChartStyle::Bar;
    m_pStyleButtons[int(EChartStyle::Line)]->setEnabled(bByDate);
    m_pStyleButtons[int(EChartStyle::LineStacked)]->setEnabled(bByDate);
    ShowGraph();
}

void CStatisticsDialog::ShowGraph()
{
    const int nType = m_pGraphType->currentIndex();
    const bool bNumbers = nType == GRAPH_NUMBERS;
    m_pPages->setCurrentIndex(bNumbers ? 0 : 1);
    m_pSaveGraph->setEnabled(!bNumbers);
    // TortoiseGit shows the graph buttons, the sort and the slider only with a graph.
    for (QToolButton *pButton : m_pStyleButtons)
    {
        pButton->setVisible(!bNumbers);
    }
    m_pSortByCount->setVisible(!bNumbers);
    m_pAuthorsLabel->setVisible(!bNumbers);
    m_pAuthors->setVisible(!bNumbers);
    if ( bNumbers )
    {
        return;
    }
    m_pStyleButtons[int(m_nStyle)]->setChecked(true);

    const QString sTitle = m_pGraphType->currentText();
    const QString sUnit = stat_data::UnitName(m_result.m_nUnit);
    switch ( nType )
    {
    case GRAPH_COMMITS_BY_DATE:
        m_pChart->SetChart(sTitle, sUnit, tr("commits"), m_result.m_unitLabels,
                           AuthorSeries([this](const QString &sAuthor) { return ToDoubles(m_result.m_commitsByUnit.value(sAuthor)); }), m_nStyle);
        break;
    case GRAPH_COMMITS_BY_AUTHOR:
        m_pChart->SetChart(sTitle, tr("author"), tr("commits"), {QString()},
                           AuthorSeries([this](const QString &sAuthor) { return QList<double>{double(m_result.m_commits.value(sAuthor))}; }), m_nStyle);
        break;
    case GRAPH_AUTHORSHIP:
        m_pChart->SetChart(sTitle, tr("author"), tr("Percents"), {QString()},
                           AuthorSeries([this](const QString &sAuthor) { return QList<double>{m_result.m_authorship.value(sAuthor)}; }), m_nStyle);
        break;
    case GRAPH_LINES_ALL_BY_DATE:
        m_pChart->SetChart(sTitle, sUnit, tr("Changed lines including added/deleted files"), m_result.m_unitLabels,
                           AuthorSeries([this](const QString &sAuthor) { return ToDoubles(m_result.m_linesAllByUnit.value(sAuthor)); }), m_nStyle);
        break;
    case GRAPH_LINES_MODIFIED_BY_DATE:
        m_pChart->SetChart(sTitle, sUnit, tr("Changed lines not including added/deleted files"), m_result.m_unitLabels,
                           AuthorSeries([this](const QString &sAuthor) { return ToDoubles(m_result.m_linesModifiedByUnit.value(sAuthor)); }), m_nStyle);
        break;
    }
}

void CStatisticsDialog::UpdateAuthorsTip()
{
    const qsizetype nShown = std::min<qsizetype>(m_pAuthors->value(), m_result.m_authors.size());
    // An empty log has no authors.
    if ( nShown == 0 )
    {
        m_pAuthors->setToolTip(QString());
        return;
    }
    // The text of TortoiseGit.
    const int nMinCommits = m_result.m_commits.value(m_result.m_authors[nShown - 1]);
    m_pAuthors->setToolTip(tr("%1 most active author(s) with at least %2 commits each (%3 %)")
                               .arg(nShown).arg(nMinCommits).arg(qsizetype(nMinCommits) * 100 / m_commits.size()));
}

QList<CChartSeries> CStatisticsDialog::AuthorSeries(const std::function<QList<double>(const QString &)> &values) const
{
    const QStringList &authors = m_result.m_authors;
    qsizetype nShown = m_pAuthors->value();
    // As in TortoiseGit: one author alone is not a group of others.
    if ( nShown + 1 == authors.size() )
    {
        ++nShown;
    }
    QStringList shown = authors.mid(0, nShown);
    // TortoiseGit sorts the names by their characters: the capital letters first.
    if ( !m_pSortByCount->isChecked() )
    {
        shown.sort(Qt::CaseSensitive);
    }
    QList<CChartSeries> series;
    for (const QString &sAuthor : std::as_const(shown))
    {
        series << CChartSeries{sAuthor, values(sAuthor)};
    }
    if ( nShown < authors.size() )
    {
        QList<double> sums = values(authors[nShown]);
        for (qsizetype i = nShown + 1; i < authors.size(); ++i)
        {
            const QList<double> other = values(authors[i]);
            for (qsizetype k = 0; k < sums.size(); ++k)
            {
                sums[k] += other[k];
            }
        }
        series << CChartSeries{tr("Others (%1)").arg(authors.size() - nShown), sums};
    }
    return series;
}

void CStatisticsDialog::SaveGraph()
{
    QString sFile = QFileDialog::getSaveFileName(this, tr("Save graph as"), QString(), tr("Pictures (*.png *.jpg *.bmp)"));
    // Cancel gives no file.
    if ( sFile.isEmpty() )
    {
        return;
    }
    // As in TortoiseGit, a name without a picture extension gets one.
    if ( !QStringList{"png", "jpg", "jpeg", "bmp"}.contains(QFileInfo(sFile).suffix().toLower()) )
    {
        sFile += QStringLiteral(".png");
    }
    m_pChart->grab().save(sFile);
}
