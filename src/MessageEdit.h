#ifndef __MESSAGE_EDIT_H__
#define __MESSAGE_EDIT_H__
#pragma once

#include <QCompleter>
#include <QPlainTextEdit>
#include <QStringListModel>

class QMenu;

// The message field of the commit dialog. As in TortoiseGit, it proposes the paths and the names of the files
// of the list: after three characters of a word, or with Ctrl+Space.
class CMessageEdit final : public QPlainTextEdit
{
    Q_OBJECT

// Construction/Destruction
public:
    CMessageEdit();

// Operations
public:
    // The texts that the field proposes.
    void SetWords(const QStringList &words);

signals:
    // The context menu of the field opens: the receiver can add commands to it.
    void ContextMenuOpens(QMenu &menu);

protected:
    void keyPressEvent(QKeyEvent *pEvent) override;
    void contextMenuEvent(QContextMenuEvent *pEvent) override;

private:
    QString WordBeforeCursor() const;
    void InsertCompletion(const QString &sCompletion);

// Attributes
private:
    QStringListModel m_words;
    QCompleter m_completer;
};

#endif
