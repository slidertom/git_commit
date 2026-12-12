#ifndef __PULL_DIALOG_H__
#define __PULL_DIALOG_H__
#pragma once

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QRadioButton;
class QSpinBox;

// Pull dialog for a repository, as the pull dialog of TortoiseGit.
class CPullDialog final : public QDialog
{
    Q_OBJECT

// Construction/Destruction
public:
    // sTop: root folder of the repository; sTitlePath: the path in the window title.
    CPullDialog(const QString &sTop, const QString &sTitlePath);
    ~CPullDialog() override;

// Operations
private:
    void FillRemotes(const QString &sSelect);
    void FillRemoteBranches();
    void UpdateEnabled();
    void Pull();

// Attributes
private:
    const QString m_sTop;
    QRadioButton *m_pRemoteMode;
    QComboBox *m_pRemote;
    QRadioButton *m_pUrlMode;
    QLineEdit *m_pUrl;
    QComboBox *m_pRemoteBranch;
    QCheckBox *m_pNoFastForward;
    QCheckBox *m_pFastForwardOnly;
    QCheckBox *m_pSquash;
    QCheckBox *m_pNoCommit;
    QCheckBox *m_pRebase;
    QCheckBox *m_pTags;
    QCheckBox *m_pPrune;
    QCheckBox *m_pDepth;
    QSpinBox *m_pDepthValue;
};

#endif
