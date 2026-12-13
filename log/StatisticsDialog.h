#ifndef __STATISTICS_DIALOG_H__
#define __STATISTICS_DIALOG_H__
#pragma once

#include <functional>

#include <QDialog>
#include <QElapsedTimer>
#include <QHash>
#include <QProcess>
#include <QSet>
#include <QStringList>

#include "StatChart.h"
#include "StatisticsData.h"

class QAction;
class QCheckBox;
class QComboBox;
class QLabel;
class QSlider;
class QStackedWidget;
class QToolButton;

// The statistics window of the TortoiseGit log dialog: numbers, commits by date and by author, percent of authorship and
// changed lines, for the revisions that the log shows.
class CStatisticsDialog final : public QDialog
{
    Q_OBJECT

// Construction/Destruction
public:
    // revisionArgs: the revision and walk arguments of the log; paths: its paths; hashes: the revisions that the log shows.
    CStatisticsDialog(const QString &sTop, const QStringList &revisionArgs, const QStringList &paths, const QSet<QByteArray> &hashes, QWidget &parent);
    ~CStatisticsDialog() override;

// Implementation
private:
    QWidget &CreateNumbersPage();
    void OnLogFinished(int nExitCode);
    void OnNumstatOutput();
    void OnNumstatFinished(int nExitCode);
    void ReadNumstat(const QByteArray &records);
    void Recompute();
    void ShowNumbers();
    void ShowGraph();
    void OnGraphTypeChanged();
    void UpdateAuthorsTip();
    // The series of the authors that the slider shows one by one, and one series for the others. values: the values of an author.
    QList<CChartSeries> AuthorSeries(const std::function<QList<double>(const QString &)> &values) const;
    void SaveGraph();

// Attributes
private:
    const QString m_sTop;
    const QStringList m_revisionArgs;
    const QStringList m_paths;
    const QSet<QByteArray> m_hashes;
    QProcess m_logProc;
    QProcess m_numstatProc;
    QByteArray m_numstatBuffer;   // output of git log --numstat after the last complete record
    QElapsedTimer m_progressTime; // the progress text changes at most a few times each second
    QList<CStatCommit> m_commits; // the revisions that the log shows, in the order of the log
    QHash<QByteArray, qsizetype> m_index;  // hash -> index in m_commits
    int m_nNumstatCommits {0};    // the revisions with their file changes
    bool m_bFileChanges {false};  // all file changes are read
    CStatResult m_result;
    EChartStyle m_nStyle {EChartStyle::Line};

    QComboBox *m_pGraphType;
    QStackedWidget *m_pPages;
    CStatChart *m_pChart;
    QLabel *m_pProgress;
    QCheckBox *m_pCaseSensitive;
    QCheckBox *m_pCommitterNames;
    QCheckBox *m_pCommitDates;
    QCheckBox *m_pSortByCount;
    QLabel *m_pAuthorsLabel;
    QSlider *m_pAuthors;
    QToolButton *m_pStyleButtons[5];
    QAction *m_pSaveGraph;

    // The numbers page.
    QLabel *m_pUnitsTitle;
    QLabel *m_pUnits;
    QLabel *m_pAuthorCount;
    QLabel *m_pCommitCount;
    QLabel *m_pFileChanges;
    QLabel *m_pLinesAll;
    QLabel *m_pLinesModified;
    QLabel *m_pRowTitles[4];     // commits each unit, most active author, least active author, file changes each unit
    QLabel *m_pRowValues[4][4];  // name, average, minimum, maximum
};

#endif
