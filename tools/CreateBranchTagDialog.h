#ifndef __CREATE_BRANCH_TAG_DIALOG_H__
#define __CREATE_BRANCH_TAG_DIALOG_H__
#pragma once

#include <QDialog>

class CChooseVersionBox;
class QCheckBox;
class QGroupBox;
class QLineEdit;
class QPlainTextEdit;

// What the dialog creates.
enum class ENewRef
{
    Branch,
    Tag
};

// Create Branch and Create Tag dialog, as the one dialog of TortoiseGit for both: the name, the base (HEAD, a branch, a tag
// or a commit), Force, and for a branch Track, Switch to new branch and a description, for a tag Sign, Push and a message.
class CCreateBranchTagDialog final : public QDialog
{
// Construction/Destruction
public:
    // sTop: root folder of the repository; sTitlePath: the path in the window title;
    // sRevision: a revision for "Commit" (from the log dialog), or empty for HEAD.
    CCreateBranchTagDialog(ENewRef nNewRef, const QString &sTop, const QString &sTitlePath, const QString &sRevision);
    ~CCreateBranchTagDialog() override;

// Implementation
private:
    QString SettingsKey(const QString &sName) const;
    void OnVersionChanged();
    void OnNameEdited(const QString &sName);
    void Create();

// Attributes
private:
    const ENewRef m_nNewRef;
    const QString m_sTop;
    QString m_sProposal;  // the name of the last proposal from a remote branch
    QLineEdit *m_pName;
    CChooseVersionBox *m_pVersion;
    QCheckBox *m_pTrack;
    QCheckBox *m_pForce;
    QCheckBox *m_pSwitch;
    QCheckBox *m_pSign;
    QCheckBox *m_pPush;
    QPlainTextEdit *m_pMessage;  // the description of a branch, the message of a tag
};

#endif
