#ifndef __REPO_BROWSER_DIALOG_H__
#define __REPO_BROWSER_DIALOG_H__
#pragma once

#include <QDialog>
#include <QHash>
#include <QProcess>
#include <QTemporaryDir>

class QLabel;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

// Kind of an entry of a folder of a revision.
enum class ERepoKind
{
    Folder,
    Submodule,
    File
};

// One entry of a folder of a revision: a line of "git ls-tree -l".
class CRepoEntry final
{
// Attributes
public:
    QString m_sName;
    QString m_sPath;     // path from the root folder of the repository
    QByteArray m_hash;   // the object: a tree, a blob, or the commit of a submodule
    ERepoKind m_nKind {ERepoKind::File};
    qint64 m_nSize {0};  // only for a file
};

// Repository Browser, as the repository browser of TortoiseGit: the folders and files of a revision, without a checkout.
class CRepoBrowserDialog final : public QDialog
{
// Construction/Destruction
public:
    // sTop: root folder of the repository; sPath: the folder or file to show first, from sTop; sRevision: the revision.
    CRepoBrowserDialog(const QString &sTop, const QString &sPath, const QString &sRevision);
    ~CRepoBrowserDialog() override;

// Implementation
private:
    void Load(const QString &sPath);
    const QList<CRepoEntry> &Entries(const QString &sFolder);
    void AddSubfolders(QTreeWidgetItem &item);
    void ShowFolder(const QString &sFolder);
    void FillList(const QString &sFolder);
    void UpdateInfo();
    QList<const CRepoEntry *> SelectedEntries() const;
    const CRepoEntry &EntryOf(const QTreeWidgetItem &item) const;
    void OpenEntry(const CRepoEntry &entry);
    QString SaveTempFile(const CRepoEntry &entry);
    void ChooseRevision();
    void OnLogFinished();
    void OnListMenu(const QPoint &pos);
    void OnTreeMenu(const QPoint &pos);
    void ShowLog(const QString &sPath);
    void CopyHashes(const QList<const CRepoEntry *> &entries);

// Attributes
private:
    const QString m_sTop;
    QString m_sRevision;
    QString m_sFolder;                                // the folder of the list
    QHash<QString, QList<CRepoEntry>> m_entries;      // folder -> its entries, read when a folder shows the first time
    QString m_sDiffPath;                              // "Prepare diff": the marked file and its revision
    QString m_sDiffRevision;
    QTemporaryDir m_tempDir;                          // the files that "Open" shows
    QProcess m_logProc;                               // the log dialog in its select mode, for the revision button
    QLabel *m_pPath;
    QPushButton *m_pRevision;
    QTreeWidget *m_pTree;
    QTreeWidget *m_pList;
    QLabel *m_pInfo;
};

#endif
