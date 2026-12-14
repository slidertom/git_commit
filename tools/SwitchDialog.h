#ifndef __SWITCH_DIALOG_H__
#define __SWITCH_DIALOG_H__
#pragma once

#include <QDialog>
#include <QProcess>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QRadioButton;
class QToolButton;

// Switch/Checkout dialog, as the switch dialog of TortoiseGit: a branch, a tag or a commit, and the options of git checkout.
class CSwitchDialog final : public QDialog
{
    Q_OBJECT

// Construction/Destruction
public:
    // sTop: root folder of the repository; sTitlePath: the path in the window title;
    // sRevision: a revision for "Commit" (from the log dialog), or empty for the current branch.
    CSwitchDialog(const QString &sTop, const QString &sTitlePath, const QString &sRevision);
    ~CSwitchDialog() override;

// Implementation
private:
    QString Version() const;
    bool IsRemoteBranch() const;
    void OnChoiceChanged();
    void UpdateBranchOptions();
    void OnNewBranchEdited(const QString &sName);
    void BrowseReferences();
    void ChooseCommit();
    void OnLogFinished();
    void Switch();

// Attributes
private:
    const QString m_sTop;
    QProcess m_logProc;  // the log dialog in its select mode, for the "..." of the commit
    QRadioButton *m_pBranchChoice;
    QRadioButton *m_pTagChoice;
    QRadioButton *m_pCommitChoice;
    QComboBox *m_pBranch;
    QComboBox *m_pTag;
    QComboBox *m_pCommit;
    QToolButton *m_pBrowse;
    QToolButton *m_pChooseCommit;
    QCheckBox *m_pNewBranch;
    QLineEdit *m_pNewBranchName;
    QCheckBox *m_pForce;
    QCheckBox *m_pMerge;
    QCheckBox *m_pTrack;
    QCheckBox *m_pOverride;
};

#endif
