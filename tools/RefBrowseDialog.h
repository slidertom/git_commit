#ifndef __REF_BROWSE_DIALOG_H__
#define __REF_BROWSE_DIALOG_H__
#pragma once

#include <QDialog>

class QTreeWidget;

// "Browse References" for the "..." button of the branch: the local and the remote branches with the date, the author and the
// subject of their last commit, the newest first, and a filter.
class CRefBrowseDialog final : public QDialog
{
// Construction
public:
    CRefBrowseDialog(const QString &sTop, QWidget &parent);

// Operations
public:
    // The selected branch as the switch dialog lists it: "<branch>" or "remotes/<remote>/<branch>".
    QString SelectedBranch() const;

// Attributes
private:
    QTreeWidget *m_pRefs;
};

#endif
