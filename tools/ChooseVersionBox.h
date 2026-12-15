#ifndef __CHOOSE_VERSION_BOX_H__
#define __CHOOSE_VERSION_BOX_H__
#pragma once

#include <QGroupBox>
#include <QProcess>

class QComboBox;
class QRadioButton;
class QToolButton;

// The choice of a version of TortoiseGit ("Switch To", "Base On"): HEAD, a branch, a tag or a commit. "..." of the branch
// opens "Browse References", "..." of the commit opens the log dialog to select a revision.
class CChooseVersionBox final : public QGroupBox
{
    Q_OBJECT

// Construction/Destruction
public:
    // bHead: the first choice is "HEAD (<current branch>)", as in the Create Branch dialog of TortoiseGit.
    CChooseVersionBox(const QString &sTitle, const QString &sTop, bool bHead, QWidget &parent);
    ~CChooseVersionBox() override;

// Operations
public:
    // Selects the choice that starts the dialog: "Commit" with sRevision, or else HEAD or the current branch.
    void Start(const QString &sRevision);
    bool IsTag() const;
    bool IsCommit() const;
    bool IsRemoteBranch() const;
    // The chosen version as the lists show it: "HEAD", "<branch>", "remotes/<remote>/<branch>", "<tag>" or the commit text.
    QString Version() const;
    // The chosen version for git: "<remote>/<branch>" for a remote branch, "refs/tags/<tag>" for a tag (so that a branch with the
    // same name does not count), else Version().
    QString GitRef() const;

signals:
    void changed();

// Implementation
private:
    void UpdateEnabled();
    void BrowseReferences();
    void ChooseCommit();
    void OnLogFinished();

// Attributes
private:
    const QString m_sTop;
    QProcess m_logProc;  // the log dialog in its select mode, for the "..." of the commit
    QRadioButton *m_pHeadChoice;  // hidden without bHead
    QRadioButton *m_pBranchChoice;
    QRadioButton *m_pTagChoice;
    QRadioButton *m_pCommitChoice;
    QComboBox *m_pBranch;
    QComboBox *m_pTag;
    QComboBox *m_pCommit;
    QToolButton *m_pBrowse;
    QToolButton *m_pChooseCommit;
};

#endif
