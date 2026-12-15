#ifndef __CREATE_BRANCH_DIALOG_H__
#define __CREATE_BRANCH_DIALOG_H__
#pragma once

#include <QDialog>

class CChooseVersionBox;
class QCheckBox;
class QLineEdit;
class QPlainTextEdit;

// Create Branch dialog, as the Create Branch dialog of TortoiseGit: the name, the base (HEAD, a branch, a tag or a commit),
// Track, Force, Switch to new branch and a description.
class CCreateBranchDialog final : public QDialog
{
// Construction/Destruction
public:
    // sTop: root folder of the repository; sTitlePath: the path in the window title;
    // sRevision: a revision for "Commit" (from the log dialog), or empty for HEAD.
    CCreateBranchDialog(const QString &sTop, const QString &sTitlePath, const QString &sRevision);
    ~CCreateBranchDialog() override;

// Implementation
private:
    void OnVersionChanged();
    void OnNameEdited(const QString &sName);
    void Create();

// Attributes
private:
    const QString m_sTop;
    QString m_sProposal;  // the name of the last proposal from a remote branch
    QLineEdit *m_pName;
    CChooseVersionBox *m_pVersion;
    QCheckBox *m_pTrack;
    QCheckBox *m_pForce;
    QCheckBox *m_pSwitch;
    QPlainTextEdit *m_pDescription;
};

#endif
