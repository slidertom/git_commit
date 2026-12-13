#ifndef __DIFF_DIALOG_H__
#define __DIFF_DIALOG_H__
#pragma once

#include <QString>

namespace diff_dialog
{
    // Starts git-diff-dialog, the side-by-side diff window, for the repository with the root folder sTop.
    // sLeft, sRight: "<revision>:<path>", or the absolute path of a working tree file.
    void Start(const QString &sTop, const QString &sLeft, const QString &sRight);
}

#endif
