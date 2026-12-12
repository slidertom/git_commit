#include <QApplication>
#include <QDir>
#include <QFileInfo>

#include "CommitDialog.h"
#include "repository.h"

// git-commit-dialog [<file or folder>...]
// Commit dialog for the changed files of the given paths. Without a path: of the current folder.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("git-commit-dialog"));
    QCoreApplication::setApplicationName(QStringLiteral("git-commit-dialog"));
    QGuiApplication::setDesktopFileName(QStringLiteral("git-commit-dialog"));

    QStringList args = QCoreApplication::arguments().mid(1);
    if ( args.isEmpty() )
    {
        args << QStringLiteral(".");
    }

    const QFileInfo first(args.first());
    const std::optional<QDir> topDir = repository::Open(first);
    if ( !topDir )
    {
        return 1;
    }

    QStringList paths;
    for (const QString &sArg : args)
    {
        paths << topDir->relativeFilePath(QFileInfo(sArg).canonicalFilePath());
    }

    CCommitDialog dialog(topDir->path(), paths, first.canonicalFilePath());
    dialog.exec();
    return 0;
}
