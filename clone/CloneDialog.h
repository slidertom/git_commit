#ifndef __CLONE_DIALOG_H__
#define __CLONE_DIALOG_H__
#pragma once

#include <QDialog>
#include <QMetaObject>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QSpinBox;

// Clone dialog, as the clone dialog of TortoiseGit: clones a repository into a new folder.
class CCloneDialog final : public QDialog
{
    Q_OBJECT

// Construction/Destruction
public:
    // sFolder: the folder that gets the folder of the clone.
    explicit CCloneDialog(const QString &sFolder);
    ~CCloneDialog() override;

// Operations
private:
    void TakeClipboardUrl();
    void OnUrlChanged(const QString &sUrl);
    void UpdateEnabled();
    void Clone();

// Attributes
private:
    QMetaObject::Connection m_clipboardConnection;  // until the first clipboard change or the first edit of the URL
    QString m_sName;                                // the repository name of the URL: the last part of the directory
    QComboBox *m_pUrl;
    QLineEdit *m_pDirectory;
    QCheckBox *m_pDepth;
    QSpinBox *m_pDepthValue;
    QCheckBox *m_pRecursive;
    QCheckBox *m_pBare;
    QCheckBox *m_pNoCheckout;
    QCheckBox *m_pBranch;
    QLineEdit *m_pBranchName;
    QCheckBox *m_pOrigin;
    QLineEdit *m_pOriginName;
};

#endif
