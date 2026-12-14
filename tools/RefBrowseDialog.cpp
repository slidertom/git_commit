#include "RefBrowseDialog.h"

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "git_util.h"

enum
{
    COL_BRANCH,
    COL_DATE,
    COL_AUTHOR,
    COL_SUBJECT
};

CRefBrowseDialog::CRefBrowseDialog(const QString &sTop, QWidget &parent)
    : QDialog(&parent)
{
    setWindowTitle(tr("Browse References"));
    auto *pFilter = new QLineEdit;
    pFilter->setPlaceholderText(tr("Filter"));
    pFilter->setClearButtonEnabled(true);
    m_pRefs = new QTreeWidget;
    m_pRefs->setRootIsDecorated(false);
    m_pRefs->setHeaderLabels({tr("Branch"), tr("Date"), tr("Author"), tr("Subject")});

    const QByteArray output = git_util::Run(sTop, {"for-each-ref", "--sort=-committerdate",
        "--format=%(refname)%00%(committerdate:short)%00%(authorname)%00%(subject)", "refs/heads", "refs/remotes"}).m_output;
    for (const QByteArray &line : output.split('\n'))
    {
        const QList<QByteArray> fields = line.split('\0');
        // The empty line at the end, and <remote>/HEAD, a symbolic ref and not a branch.
        if ( fields.size() < 4 || fields[0].endsWith("/HEAD") )
        {
            continue;
        }
        const QString sRef = QString::fromUtf8(fields[0]);
        auto *pItem = new QTreeWidgetItem(m_pRefs);
        pItem->setText(COL_BRANCH, sRef.startsWith(QLatin1String("refs/heads/")) ? sRef.mid(11) : sRef.mid(5));
        pItem->setText(COL_DATE, QString::fromUtf8(fields[1]));
        pItem->setText(COL_AUTHOR, QString::fromUtf8(fields[2]));
        pItem->setText(COL_SUBJECT, QString::fromUtf8(fields[3]));
    }
    m_pRefs->header()->resizeSections(QHeaderView::ResizeToContents);

    auto *pButtons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *pLayout = new QVBoxLayout(this);
    pLayout->addWidget(pFilter);
    pLayout->addWidget(m_pRefs, 1);
    pLayout->addWidget(pButtons);
    resize(800, 500);

    connect(pFilter, &QLineEdit::textChanged, this, [this](const QString &sText)
    {
        for (int i = 0; i < m_pRefs->topLevelItemCount(); ++i)
        {
            QTreeWidgetItem &item = *m_pRefs->topLevelItem(i);
            item.setHidden(!item.text(COL_BRANCH).contains(sText, Qt::CaseInsensitive) && !item.text(COL_SUBJECT).contains(sText, Qt::CaseInsensitive));
        }
    });
    connect(m_pRefs, &QTreeWidget::itemDoubleClicked, this, &QDialog::accept);
    // OK needs a selected branch: the list starts without a current item.
    QPushButton &ok = *pButtons->button(QDialogButtonBox::Ok);
    ok.setEnabled(false);
    connect(m_pRefs, &QTreeWidget::currentItemChanged, &ok, [&ok] { ok.setEnabled(true); });
    connect(pButtons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    pFilter->setFocus();
}

QString CRefBrowseDialog::SelectedBranch() const
{
    return m_pRefs->currentItem()->text(COL_BRANCH);
}
