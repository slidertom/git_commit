#ifndef __LOG_DIALOG_H__
#define __LOG_DIALOG_H__
#pragma once

#include <QDialog>
#include <QElapsedTimer>
#include <QProcess>
#include <QStringList>
#include <QTimer>

#include "LogDelegates.h"
#include "LogModel.h"

class QAbstractItemModel;
class QAction;
class QCheckBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSplitter;
class QTableView;
class QTreeWidget;
class QTreeWidgetItem;

// Log dialog of a repository, a folder or a file, as the log dialog of TortoiseGit.
class CLogDialog final : public QDialog
{
    Q_OBJECT

// Construction/Destruction
public:
    // sTop: root folder of the repository; paths: the folder or file of the log, from sTop (empty for the root folder);
    // sTitlePath: the path in the window title.
    CLogDialog(const QString &sTop, const QStringList &paths, const QString &sTitlePath);
    ~CLogDialog() override;

// Operations
public:
    QStringList SelectedHashes() const;

private:
    void Reload();
    void UpdateGraphWidth();
    void SetGraphWidth(int nWidth);
    QStringList WalkArgs() const;
    void ShowStatistics();
    void OnLogOutput();
    void FlushLog();
    void OnLogFinished(int nExitCode, QProcess::ExitStatus nExitStatus);
    void UpdateStatus();
    void ApplyFilter();
    void SetViewModel(QAbstractItemModel &model);
    QStringList PathArgs() const;
    void OnCurrentChanged();
    void LoadDetails();
    void OnNameStatusFinished(int nExitCode, QProcess::ExitStatus nExitStatus);
    void OnNumstatFinished(int nExitCode, QProcess::ExitStatus nExitStatus);
    void OnRevisionMenu(const QPoint &pos);
    void OnFileMenu(const QPoint &pos);
    void CompareWithBase(const QTreeWidgetItem &item);
    void ShowDiff(const QString &sTitle, const QStringList &args);
    void RunAndReload(const QString &sQuestion, const QList<QStringList> &commands);

// Attributes
private:
    const QString m_sTop;
    const QStringList m_paths;
    CLogModel m_model;
    CLogFilter m_filter;
    CGraphDelegate m_graphDelegate;
    CMessageDelegate m_messageDelegate;
    QProcess m_logProc;
    QByteArray m_logBuffer;        // output of git log after the last complete record
    QElapsedTimer m_loadTime;
    qint64 m_nLoadMs {0};          // the time of the last complete load
    QProcess m_messageProc;
    QProcess m_nameStatusProc;
    QProcess m_numstatProc;
    QTimer m_detailsTimer;         // a fast walk through the list loads only the details of the last revision
    QTimer m_filterTimer;          // the filter starts after a short pause in the typing
    QTimer m_flushTimer;           // the list takes the new revisions in a few large parts: each part costs a new layout of the view
    QByteArray m_detailsHash;      // the revision of the details
    QLineEdit *m_pSearch;
    QDateEdit *m_pFrom;
    QDateEdit *m_pTo;
    QTableView *m_pList;
    QPlainTextEdit *m_pMessage;
    QTreeWidget *m_pFiles;
    QSplitter *m_pSplitter;
    QLabel *m_pStatus;
    QCheckBox *m_pAllBranches;
    QCheckBox *m_pWholeProject;
    QAction *m_pFirstParent;
    QAction *m_pNoMerges;
    QAction *m_pFollowRenames;
    int m_nGraphWidth {0};          // the width of the graph column that the user set by hand; 0: the lanes of the visible rows set it
    bool m_bSetGraphWidth {false};  // the dialog changes the width of the graph column itself
};

#endif
