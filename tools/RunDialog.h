#ifndef __RUN_DIALOG_H__
#define __RUN_DIALOG_H__
#pragma once

#include <QDialog>
#include <QList>
#include <QProcess>
#include <QStringList>

class QPlainTextEdit;
class QPushButton;

// Runs git commands one after the other and shows their output, as the progress dialog of TortoiseGit.
// exec() gives QDialog::Accepted when each command ended with the exit code 0.
class CRunDialog final : public QDialog
{
    Q_OBJECT

// Construction/Destruction
public:
    // sTop: root folder of the repository; commands: the arguments of each git command.
    CRunDialog(const QString &sTop, const QList<QStringList> &commands, QWidget &parent);

// Operations
public:
    void reject() override;

private:
    void StartNext();
    void AppendText(const QString &sText);
    void OnFinished(int nExitCode);

// Attributes
private:
    const QString m_sTop;
    QList<QStringList> m_commands;  // the commands that did not start yet
    QProcess m_proc;
    bool m_bSuccess {false};
    bool m_bAborted {false};
    bool m_bLineEnded {false};      // the last character was "\r": the next text replaces the line
    QPlainTextEdit *m_pOutput;
    QPushButton *m_pButton;         // "Abort" while git runs, then "Close"
};

#endif
