#ifndef __SWITCH_DIALOG_H__
#define __SWITCH_DIALOG_H__
#pragma once

#include <QDialog>

class CChooseVersionBox;
class QCheckBox;
class QLineEdit;

// Switch/Checkout dialog, as the switch dialog of TortoiseGit: a branch, a tag or a commit, and the options of git checkout.
class CSwitchDialog final : public QDialog
{
// Construction/Destruction
public:
    // sTop: root folder of the repository; sTitlePath: the path in the window title;
    // sRevision: a revision for "Commit" (from the log dialog), or empty for the current branch.
    CSwitchDialog(const QString &sTop, const QString &sTitlePath, const QString &sRevision);
    ~CSwitchDialog() override;

// Implementation
private:
    void OnVersionChanged();
    void UpdateBranchOptions();
    void OnNewBranchEdited(const QString &sName);
    void Switch();

// Attributes
private:
    const QString m_sTop;
    CChooseVersionBox *m_pVersion;
    QCheckBox *m_pNewBranch;
    QLineEdit *m_pNewBranchName;
    QCheckBox *m_pForce;
    QCheckBox *m_pMerge;
    QCheckBox *m_pTrack;
    QCheckBox *m_pOverride;
};

#endif
