#include "MessageEdit.h"

#include <QAbstractItemView>
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QScrollBar>
#include <QTextBlock>

// true for a character of a file path without spaces
static bool IsPathChar(QChar c)
{
    return c.isLetterOrNumber() || QStringLiteral("_./-").contains(c);
}

CMessageEdit::CMessageEdit()
{
    m_completer.setModel(&m_words);
    m_completer.setWidget(this);
    m_completer.setCaseSensitivity(Qt::CaseInsensitive);
    connect(&m_completer, qOverload<const QString &>(&QCompleter::activated), this, &CMessageEdit::InsertCompletion);
}

void CMessageEdit::SetWords(const QStringList &words)
{
    m_words.setStringList(words);
}

void CMessageEdit::keyPressEvent(QKeyEvent *pEvent)
{
    QAbstractItemView *pPopup = m_completer.popup();
    if ( pPopup->isVisible() )
    {
        // The completer uses these keys to accept a proposal or to close the list.
        switch ( pEvent->key() )
        {
        case Qt::Key_Enter:
        case Qt::Key_Return:
        case Qt::Key_Escape:
        case Qt::Key_Tab:
        case Qt::Key_Backtab:
            pEvent->ignore();
            return;
        }
    }

    const bool bOpenKey = pEvent->modifiers() == Qt::ControlModifier && pEvent->key() == Qt::Key_Space;
    if ( !bOpenKey )
    {
        QPlainTextEdit::keyPressEvent(pEvent);
    }

    const QString sWord = WordBeforeCursor();
    // A key without a character (an arrow key) and a short word close the list.
    if ( !bOpenKey && (pEvent->text().isEmpty() || sWord.length() < 3) )
    {
        pPopup->hide();
        return;
    }

    if ( sWord != m_completer.completionPrefix() )
    {
        m_completer.setCompletionPrefix(sWord);
        pPopup->setCurrentIndex(m_completer.completionModel()->index(0, 0));
    }
    QRect rect = cursorRect();
    rect.setWidth(pPopup->sizeHintForColumn(0) + pPopup->verticalScrollBar()->sizeHint().width());
    m_completer.complete(rect);
}

void CMessageEdit::contextMenuEvent(QContextMenuEvent *pEvent)
{
    QMenu *pMenu = createStandardContextMenu();
    emit ContextMenuOpens(*pMenu);
    pMenu->exec(pEvent->globalPos());
    delete pMenu;
}

// The start of a path or of a file name directly before the cursor.
QString CMessageEdit::WordBeforeCursor() const
{
    const QTextCursor cursor = textCursor();
    const QString sLine = cursor.block().text().left(cursor.positionInBlock());
    qsizetype nStart = sLine.length();
    while ( nStart > 0 && IsPathChar(sLine[nStart - 1]) )
    {
        --nStart;
    }
    return sLine.mid(nStart);
}

void CMessageEdit::InsertCompletion(const QString &sCompletion)
{
    // The proposal replaces the typed start of the word, because its letter case can be different.
    QTextCursor cursor = textCursor();
    cursor.movePosition(QTextCursor::Left, QTextCursor::KeepAnchor, m_completer.completionPrefix().length());
    cursor.insertText(sCompletion);
    setTextCursor(cursor);
}
