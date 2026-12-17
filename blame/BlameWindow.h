#ifndef __BLAME_WINDOW_H__
#define __BLAME_WINDOW_H__
#pragma once

#include <QHash>
#include <QMainWindow>
#include <QProcess>
#include <QTemporaryFile>

#include "BlameData.h"

class CBlameView;
class QAction;
class QActionGroup;
class QCheckBox;
class QDialog;
class QDockWidget;
class QLabel;
class QLineEdit;
class QMenu;
class QRadioButton;
class QTreeWidget;

namespace KSyntaxHighlighting
{
class SyntaxHighlighter;
}

// The blame window, as TortoiseGitBlame: the file of a revision with the commit of each line, the log of the file and the
// information of the selected commit.
class CBlameWindow final : public QMainWindow
{
    Q_OBJECT

// Construction/Destruction
public:
    // sTop: the root folder of the repository; sPath: the file, path from the root folder; sRevision: the revision of the blame;
    // nLine: the line to show, from 1.
    CBlameWindow(const QString &sTop, const QString &sPath, const QString &sRevision, int nLine);
    ~CBlameWindow() override;

// Operations
private:
    QAction &AddCheckAction(QMenu &menu, const QString &sText, const QString &sKey, bool bDefault);
    void CreateMenus(QDockWidget &logDock, QDockWidget &infoDock);
    void CreateFindDialog();
    void UpdateLogOptions();
    bool CompleteLog() const;
    // Runs git blame and git log again, with the options of the View menu. nLine: the line to show, from 0: at the top of the
    // window for bTop, else selected.
    void Load(int nLine, bool bTop);
    void OnBlameFinished(int nExitCode);
    void OnLogFinished(int nExitCode);
    void ShowLoaded();
    void UpdateColumns();
    // The revision of the log pane or another commit: git reads a commit that the log pane does not show.
    const CLogEntry &Entry(const QString &sHash);
    QString DateText(qint64 nTime) const;
    QString TipText(int nLine);
    // The text of TortoiseGit "Full data" for the revisions.
    QString FullData(const QStringList &hashes, bool bPaths);
    // Selects the commits (indexes in CBlameData::m_commits) in the view and in the log pane.
    void SelectCommits(const QSet<int> &commits, int nScrollCommit);
    void OnLineClicked(int nLine, bool bControl);
    void OnLineMenu(int nLine, const QPoint &globalPos);
    void OnLogSelectionChanged();
    void OnLogMenu(const QPoint &pos);
    void ShowCommitInfo();
    QStringList SelectedLogHashes() const;
    void ShowChange(bool bNext);
    void Find(bool bNext);
    void GoToLine();
    // Starts another blame window for a file of a revision.
    void StartBlame(const QString &sPath, const QString &sRevision, int nLine) const;
    void ShowLog() const;

// Attributes
private:
    const QString m_sTop;
    const QString m_sPath;
    const QString m_sRevision;
    QString m_sEncoding;
    QStringList m_lines;
    CBlameData m_blame;
    QList<CLogEntry> m_log;
    QHash<QString, int> m_logIndex;            // hash -> row of the log pane
    QHash<QString, int> m_blameIndex;          // hash -> index in CBlameData::m_commits
    QHash<QString, CLogEntry> m_otherCommits;  // commits that git read for the tooltips and the commit information
    int m_nShowLine {0};
    bool m_bShowTop {false};
    bool m_bBlameDone {false};
    bool m_bLogDone {false};
    QProcess m_blameProc;
    QProcess m_logProc;
    QTemporaryFile m_firstParents;  // the revisions file of "git blame -S" for "Only consider first parents on blame"

    CBlameView *m_pView;
    KSyntaxHighlighting::SyntaxHighlighter *m_pHighlighter;
    QTreeWidget *m_pLog;
    QTreeWidget *m_pInfo;
    QLabel *m_pStatus;
    QLabel *m_pEncoding;

    QAction *m_pLogId;
    QAction *m_pAuthor;
    QAction *m_pDate;
    QAction *m_pFileName;
    QAction *m_pOrigLine;
    QActionGroup *m_pDetect;
    QAction *m_pIgnoreWhitespace;
    QAction *m_pCompleteLog;
    QAction *m_pFollowRenames;
    QAction *m_pFirstParent;
    QAction *m_pColorByAge;
    QAction *m_pSyntax;
    QAction *m_pWrap;

    QDialog *m_pFindDialog;
    QLineEdit *m_pFindText;
    QCheckBox *m_pMatchCase;
    QRadioButton *m_pFindUp;
};

#endif
