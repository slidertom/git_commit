#ifndef __RECENT_MESSAGES_H__
#define __RECENT_MESSAGES_H__
#pragma once

#include <optional>

#include <QString>
#include <QStringList>

class QWidget;

// The recent commit messages of a repository, as the message history of TortoiseGit.
namespace recent_messages
{
    // The messages of the repository with the root folder sTop, the newest first.
    QStringList Load(const QString &sTop);

    // Puts sMessage at the start of the messages of the repository. The list keeps the newest 25 messages.
    void Add(const QString &sTop, const QString &sMessage);

    // Shows the messages in a dialog. Gives the selected message, or no value after "Cancel".
    std::optional<QString> Choose(const QStringList &messages, QWidget &parent);
}

#endif
