#ifndef __PUSH_DIALOG_H__
#define __PUSH_DIALOG_H__
#pragma once

#include <QDialog>
#include <QStringList>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QRadioButton;

// Push dialog for a repository, as the push dialog of TortoiseGit.
class CPushDialog final : public QDialog
{
    Q_OBJECT

// Construction/Destruction
public:
    // sTop: root folder of the repository; sTitlePath: the path in the window title.
    // sLocalRef: the ref of "Local" (the Create Tag dialog gives its new tag), or empty for the current branch.
    CPushDialog(const QString &sTop, const QString &sTitlePath, const QString &sLocalRef);
    ~CPushDialog() override;

// Operations
private:
    QString Config(const QString &sKey) const;
    void FillRemotes(const QString &sSelect);
    QStringList SelectedRemotes() const;
    void OnLocalBranchChanged(const QString &sBranch);
    void FillRemoteBranches();
    void UpdateEnabled();
    void Push();

// Attributes
private:
    const QString m_sTop;
    QString m_sConfigRecurse;  // push.recurseSubmodules: git uses it when the command has no --recurse-submodules
    QComboBox *m_pLocalBranch;
    QComboBox *m_pRemoteBranch;
    QCheckBox *m_pPushAll;
    QRadioButton *m_pRemoteMode;
    QComboBox *m_pRemote;
    QRadioButton *m_pUrlMode;
    QLineEdit *m_pUrl;
    QCheckBox *m_pForceWithLease;
    QCheckBox *m_pForce;
    QCheckBox *m_pTags;
    QCheckBox *m_pSetUpstream;
    QCheckBox *m_pSetPushRemote;
    QCheckBox *m_pSetPushBranch;
    QComboBox *m_pRecurseSubmodules;
    QLineEdit *m_pPushOption;
};

#endif
