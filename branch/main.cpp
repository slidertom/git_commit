#include <QApplication>
#include <QFileInfo>

#include "CreateBranchTagDialog.h"
#include "repository.h"

// git-branch-dialog [<file or folder> [<revision>]]
// Create Branch dialog for the repository of the path. Without a path: of the current folder.
// With a revision, the branch starts at that commit.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("git-branch-dialog"));
    QCoreApplication::setApplicationName(QStringLiteral("git-branch-dialog"));
    QGuiApplication::setDesktopFileName(QStringLiteral("git-branch-dialog"));

    const QStringList args = QCoreApplication::arguments().mid(1);
    const QFileInfo path(args.value(0, QStringLiteral(".")));
    const std::optional<QDir> topDir = repository::Open(path);
    if ( !topDir )
    {
        return 1;
    }

    CCreateBranchTagDialog dialog(ENewRef::Branch, topDir->path(), path.canonicalFilePath(), args.value(1));
    dialog.exec();
    return 0;
}
