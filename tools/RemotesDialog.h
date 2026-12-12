#ifndef __REMOTES_DIALOG_H__
#define __REMOTES_DIALOG_H__
#pragma once

#include <QDialog>
#include <QList>
#include <QStringList>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QListWidget;
class QPushButton;

// "Manage Remotes", as the remote page of the TortoiseGit settings: add, change, rename and remove the remotes of a repository.
class CRemotesDialog final : public QDialog
{
    Q_OBJECT

// Construction/Destruction
public:
    // sTop: root folder of the repository; sSelect: the remote that is selected at the start.
    CRemotesDialog(const QString &sTop, const QString &sSelect, QWidget &parent);

// Operations
public:
    void done(int nResult) override;

private:
    void FillList(const QString &sSelect);
    void OnRemoteChanged();
    void LoadRemote();
    QList<QStringList> SaveCommands(const QString &sName) const;
    bool RunCommands(const QList<QStringList> &commands);
    bool AskSave();
    void AddOrSave();
    void Rename();
    void Remove();
    void UpdateButtons();

// Attributes
private:
    const QString m_sTop;
    QString m_sLoaded;          // the remote in the fields; empty for a new remote
    bool m_bChanged {false};    // the fields have changes that are not saved
    QListWidget *m_pList;
    QLineEdit *m_pName;
    QLineEdit *m_pUrl;
    QLineEdit *m_pPushUrl;
    QComboBox *m_pTagOpt;
    QCheckBox *m_pPrune;
    QCheckBox *m_pPushDefault;
    QPushButton *m_pAddSave;
    QPushButton *m_pRename;
    QPushButton *m_pRemove;
};

#endif
