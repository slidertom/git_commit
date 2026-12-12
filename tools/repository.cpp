#include "repository.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QMessageBox>

#include "git_util.h"

std::optional<QDir> repository::Open(const QFileInfo &path)
{
    const CGitOutput top = git_util::Run(path.isDir() ? path.canonicalFilePath() : path.canonicalPath(), {"rev-parse", "--show-toplevel"});
    if ( !top.m_bOk )
    {
        QMessageBox::critical(nullptr, QCoreApplication::applicationName(), top.m_sError);
        return std::nullopt;
    }
    return QDir(QString::fromUtf8(top.m_output).trimmed());
}

QString repository::SettingsKey(const QString &sTop)
{
    return QString::fromLatin1(QCryptographicHash::hash(sTop.toUtf8(), QCryptographicHash::Sha1).toHex());
}
