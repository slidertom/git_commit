#include "recent_messages.h"

#include <QCryptographicHash>
#include <QDialog>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QSettings>
#include <QVBoxLayout>

static const int MAX_MESSAGES = 25;

// The settings key of the messages of a repository. The path of the repository is not a correct key: it has "/".
static QString Key(const QString &sTop)
{
    return QStringLiteral("recentMessages/") + QString::fromLatin1(QCryptographicHash::hash(sTop.toUtf8(), QCryptographicHash::Sha1).toHex());
}

QStringList recent_messages::Load(const QString &sTop)
{
    return QSettings().value(Key(sTop)).toStringList();
}

void recent_messages::Add(const QString &sTop, const QString &sMessage)
{
    QStringList messages = Load(sTop);
    messages.removeAll(sMessage);
    messages.prepend(sMessage);
    QSettings().setValue(Key(sTop), messages.mid(0, MAX_MESSAGES));
}

std::optional<QString> recent_messages::Choose(const QStringList &messages, QWidget &parent)
{
    QDialog dialog(&parent);
    dialog.setWindowTitle(QObject::tr("Recent messages"));

    auto *pList = new QListWidget;
    for (const QString &sMessage : messages)
    {
        // The list shows each message as one line. The item keeps the full text.
        auto *pItem = new QListWidgetItem(sMessage.simplified(), pList);
        pItem->setData(Qt::UserRole, sMessage);
    }
    pList->setCurrentRow(0);
    auto *pButtons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    auto *pLayout = new QVBoxLayout(&dialog);
    pLayout->addWidget(pList);
    pLayout->addWidget(pButtons);
    QObject::connect(pButtons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(pButtons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(pList, &QListWidget::itemDoubleClicked, &dialog, &QDialog::accept);

    dialog.resize(640, 400);
    if ( dialog.exec() != QDialog::Accepted )
    {
        return std::nullopt;
    }
    return pList->currentItem()->data(Qt::UserRole).toString();
}
