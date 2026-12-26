#ifndef __COMMIT_DIALOG_H__
#define __COMMIT_DIALOG_H__
#pragma once

#include <QDialog>
#include <QHash>
#include <QProcess>
#include <QStringList>

class CMessageEdit;
class QCheckBox;
class QDateTimeEdit;
class QLabel;
class QLineEdit;
class QMenu;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

// Commit dialog for the changed files of the given paths, as the commit dialog of TortoiseGit.
class CCommitDialog final : public QDialog
{
    Q_OBJECT

// Construction/Destruction
public:
    // sTop: root folder of the repository; paths: the files and folders of the dialog, from sTop;
    // sTitlePath: the path in the window title.
    CCommitDialog(const QString &sTop, const QStringList &paths, const QString &sTitlePath);
    ~CCommitDialog() override;

// Operations
public:
    void reject() override;

private:
    void LoadStatus();
    void SetBusy(bool bBusy);
    void OnStatusFinished(int nExitCode);
    void OnNumstatFinished(int nExitCode, QProcess::ExitStatus nExitStatus);
    QString UpdateBranch();
    void OnNewBranchToggled(bool bChecked);
    void OnAmendToggled(bool bChecked);
    void OnSignOff();
    void OnMessageMenu(QMenu &menu);
    void PasteMessage(const QString &sMessage);
    void OnCheckLink(const QString &sLink);
    void OnContextMenu(const QPoint &pos);
    void OnItemChanged(QTreeWidgetItem &item);
    void UpdateCount();
    void CompareWithBase(QTreeWidgetItem &item);
    void ShowUnifiedDiff(const QList<QTreeWidgetItem *> &items);
    void Revert(const QList<QTreeWidgetItem *> &items);
    void Commit(bool bKeepOpen, bool bPush);
    QStringList PathArgs() const;

// Attributes
private:
    const QString m_sTop;
    const QStringList m_paths;
    QString m_sSavedMessage;  // the message before "Amend Last Commit" was set
    QHash<QString, Qt::CheckState> m_checked;  // the check mark of each path of the earlier loads
    QProcess m_statusProc;
    QProcess m_numstatProc;
    QLabel *m_pBranchName;
    QCheckBox *m_pNewBranch;
    QLineEdit *m_pNewBranchName;
    CMessageEdit *m_pMessage;
    QCheckBox *m_pAmend;
    QCheckBox *m_pSetAuthorDate;
    QDateTimeEdit *m_pAuthorDate;
    QCheckBox *m_pSetAuthor;
    QLineEdit *m_pAuthor;
    QTreeWidget *m_pFileList;
    QCheckBox *m_pShowUnversioned;
    QCheckBox *m_pWholeProject;
    QLabel *m_pCountLabel;
    QToolButton *m_pCommitButton;
};

#endif
