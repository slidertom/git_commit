#include "diff_dialog.h"

#include <QCoreApplication>
#include <QProcess>

void diff_dialog::Start(const QString &sTop, const QString &sLeft, const QString &sRight)
{
    // git-diff-dialog is in the folder of the dialogs: ~/.local/bin, or the bin folder of the build.
    QProcess::startDetached(QCoreApplication::applicationDirPath() + QStringLiteral("/git-diff-dialog"), {sTop, sLeft, sRight});
}
