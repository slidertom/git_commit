#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>

#include "CommitDialog.h"
#include "git_util.h"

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

    // The repository of the first path: of the path itself for a folder, of its folder for a file.
    const QFileInfo first(args.first());
    const CGitOutput top = git_util::Run(first.isDir() ? first.canonicalFilePath() : first.canonicalPath(), {"rev-parse", "--show-toplevel"});
    if ( !top.m_bOk )
    {
        QMessageBox::critical(nullptr, QStringLiteral("Git Commit"), top.m_sError);
        return 1;
    }

    const QDir topDir(QString::fromUtf8(top.m_output).trimmed());
    QStringList paths;
    for (const QString &sArg : args)
    {
        paths << topDir.relativeFilePath(QFileInfo(sArg).canonicalFilePath());
    }

    CCommitDialog dialog(topDir.path(), paths, first.canonicalFilePath());
    dialog.exec();
    return 0;
}
