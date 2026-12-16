#include "CloneDialog.h"

#include <algorithm>

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

#include "RunDialog.h"
#include "git_util.h"
#include "widget_util.h"

using widget_util::IsOn;

// The text without the quotes around it.
static QString Unquoted(const QString &sText)
{
    if ( sText.size() > 2 && sText.front() == sText.back() && (sText.front() == QLatin1Char('"') || sText.front() == QLatin1Char('\'')) )
    {
        return sText.mid(1, sText.size() - 2);
    }
    return sText;
}

// The URL in the clipboard, as TortoiseGit takes it: the first line, when it starts as a URL or with "git clone ".
static QString ClipboardUrl()
{
    const QString sClipboard = QGuiApplication::clipboard()->text();
    const QString sText = Unquoted(sClipboard.left(sClipboard.indexOf(QLatin1Char('\n'))).trimmed());
    const QLatin1String command("git clone ");
    if ( sText.startsWith(command) )
    {
        // "git clone <url> <folder>": the first word is the URL.
        return Unquoted(sText.mid(command.size()).trimmed().section(QLatin1Char(' '), 0, 0));
    }
    for (const QLatin1String start : {QLatin1String("http://"), QLatin1String("https://"), QLatin1String("git://"), QLatin1String("ssh://"), QLatin1String("git@")})
    {
        if ( sText.startsWith(start) && sText.size() > start.size() )
        {
            return sText;
        }
    }
    return QString();
}

// The repository name in the URL, the name of the clone folder: the part after the last "/", ":" or "@", without ".git".
static QString RepositoryName(QString sUrl)
{
    while ( sUrl.endsWith(QLatin1Char('/')) )
    {
        sUrl.chop(1);
    }
    QString sName = sUrl.mid(std::max({sUrl.lastIndexOf(QLatin1Char('/')), sUrl.lastIndexOf(QLatin1Char(':')), sUrl.lastIndexOf(QLatin1Char('@'))}) + 1);
    if ( sName.endsWith(QLatin1String(".git"), Qt::CaseInsensitive) )
    {
        sName.chop(4);
    }
    return sName;
}

CCloneDialog::CCloneDialog(const QString &sFolder)
{
    setWindowTitle(tr("%1 - Clone").arg(sFolder));
    QSettings settings;

    m_pUrl = new QComboBox;
    m_pUrl->setEditable(true);
    m_pUrl->setInsertPolicy(QComboBox::NoInsert);
    // A long URL in the list does not make the dialog wide.
    m_pUrl->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_pUrl->setMinimumContentsLength(40);
    m_pUrl->addItems(settings.value("urlHistory").toStringList());
    auto *pBrowseUrl = new QPushButton(tr("Browse..."));
    pBrowseUrl->setToolTip(tr("Select the folder of a local repository."));
    m_pDirectory = new QLineEdit(sFolder);
    auto *pBrowseDirectory = new QPushButton(tr("Browse..."));

    m_pDepth = new QCheckBox(tr("Depth"));
    m_pDepth->setToolTip(tr("--depth: a shallow clone, with only the given number of the last commits."));
    m_pDepthValue = new QSpinBox;
    m_pDepthValue->setRange(1, 1000000);
    m_pRecursive = new QCheckBox(tr("Recursive"));
    m_pRecursive->setToolTip(tr("--recurse-submodules: clone also the submodules, with their default settings."));
    m_pRecursive->setChecked(settings.value("recursive").toBool());
    m_pBare = new QCheckBox(tr("Clone into Bare Repo"));
    m_pBare->setToolTip(tr("--bare: a repository without a working tree."));
    m_pNoCheckout = new QCheckBox(tr("No Checkout"));
    m_pNoCheckout->setToolTip(tr("--no-checkout: do not fill the working tree after the clone."));
    m_pBranch = new QCheckBox(tr("Branch"));
    m_pBranch->setToolTip(tr("--branch: HEAD of the clone is this branch (or tag), not the HEAD branch of the remote."));
    m_pBranchName = new QLineEdit;
    m_pOrigin = new QCheckBox(tr("Origin Name"));
    m_pOrigin->setToolTip(tr("--origin: the name of the remote, in place of \"origin\"."));
    m_pOriginName = new QLineEdit;

    auto *pOptionRow = new QHBoxLayout;
    pOptionRow->addWidget(m_pDepth);
    pOptionRow->addWidget(m_pDepthValue);
    pOptionRow->addSpacing(12);
    pOptionRow->addWidget(m_pRecursive);
    pOptionRow->addWidget(m_pBare);
    pOptionRow->addWidget(m_pNoCheckout);
    pOptionRow->addStretch(1);
    auto *pNameRow = new QHBoxLayout;
    pNameRow->addWidget(m_pBranch);
    pNameRow->addWidget(m_pBranchName);
    pNameRow->addSpacing(12);
    pNameRow->addWidget(m_pOrigin);
    pNameRow->addWidget(m_pOriginName);
    auto *pCloneGroup = new QGroupBox(tr("Clone Existing Repository"));
    auto *pCloneLayout = new QGridLayout(pCloneGroup);
    pCloneLayout->addWidget(new QLabel(tr("URL:")), 0, 0);
    pCloneLayout->addWidget(m_pUrl, 0, 1);
    pCloneLayout->addWidget(pBrowseUrl, 0, 2);
    pCloneLayout->addWidget(new QLabel(tr("Directory:")), 1, 0);
    pCloneLayout->addWidget(m_pDirectory, 1, 1);
    pCloneLayout->addWidget(pBrowseDirectory, 1, 2);
    pCloneLayout->addLayout(pOptionRow, 2, 0, 1, 3);
    pCloneLayout->addLayout(pNameRow, 3, 0, 1, 3);
    pCloneLayout->setColumnStretch(1, 1);

    auto *pButtons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    auto *pLayout = new QVBoxLayout(this);
    pLayout->addWidget(pCloneGroup);
    pLayout->addStretch(1);
    pLayout->addWidget(pButtons);

    resize(640, 0);
    restoreGeometry(settings.value("geometry").toByteArray());

    // As in TortoiseGit: the URL in the clipboard, else the last URL. The directory gets the repository name.
    TakeClipboardUrl();
    OnUrlChanged(m_pUrl->currentText());
    connect(m_pUrl, &QComboBox::editTextChanged, this, &CCloneDialog::OnUrlChanged);
    // On Wayland a program gets the clipboard only when its window has the focus, so the clipboard changes after the start.
    m_clipboardConnection = connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, &CCloneDialog::TakeClipboardUrl, Qt::SingleShotConnection);
    // A URL that the user entered or selected stays.
    const auto stopClipboard = [this] { disconnect(m_clipboardConnection); };
    connect(m_pUrl->lineEdit(), &QLineEdit::textEdited, this, stopClipboard);
    connect(m_pUrl, &QComboBox::activated, this, stopClipboard);

    connect(pBrowseUrl, &QPushButton::clicked, this, [this, stopClipboard]
    {
        const QString sFolder = QFileDialog::getExistingDirectory(this, tr("Browse for the repository"), m_pUrl->currentText().trimmed());
        if ( sFolder.isEmpty() )
        {
            return;
        }
        stopClipboard();
        m_pUrl->setEditText(sFolder);
    });
    connect(pBrowseDirectory, &QPushButton::clicked, this, [this]
    {
        const QString sFolder = QFileDialog::getExistingDirectory(this, tr("Browse for the directory"), m_pDirectory->text().trimmed());
        if ( !sFolder.isEmpty() )
        {
            m_pDirectory->setText(sFolder);
        }
    });
    for (QCheckBox *pBox : {m_pDepth, m_pRecursive, m_pBare, m_pNoCheckout, m_pBranch, m_pOrigin})
    {
        connect(pBox, &QCheckBox::toggled, this, &CCloneDialog::UpdateEnabled);
    }
    connect(pButtons, &QDialogButtonBox::accepted, this, &CCloneDialog::Clone);
    connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    UpdateEnabled();
}

CCloneDialog::~CCloneDialog()
{
    QSettings().setValue("geometry", saveGeometry());
}

void CCloneDialog::TakeClipboardUrl()
{
    const QString sUrl = ClipboardUrl();
    if ( !sUrl.isEmpty() )
    {
        m_pUrl->setEditText(sUrl);
    }
}

// As in TortoiseGit, the directory ends with the repository name: the name of the new URL replaces the name of the last URL.
void CCloneDialog::OnUrlChanged(const QString &sUrl)
{
    QString sDirectory = QDir::cleanPath(m_pDirectory->text().trimmed());
    if ( !m_sName.isEmpty() && sDirectory.endsWith(QLatin1Char('/') + m_sName) )
    {
        sDirectory.chop(m_sName.size() + 1);
    }
    m_sName = RepositoryName(sUrl.trimmed());
    m_pDirectory->setText(QDir::cleanPath(sDirectory + QLatin1Char('/') + m_sName));
}

// As in TortoiseGit: a bare repository has no working tree, so it has no checkout and no submodules.
void CCloneDialog::UpdateEnabled()
{
    m_pDepthValue->setEnabled(m_pDepth->isChecked());
    m_pBare->setEnabled(!m_pRecursive->isChecked() && !m_pNoCheckout->isChecked());
    m_pRecursive->setEnabled(!m_pBare->isChecked());
    m_pNoCheckout->setEnabled(!m_pBare->isChecked());
    m_pBranchName->setEnabled(m_pBranch->isChecked());
    m_pOriginName->setEnabled(m_pOrigin->isChecked());
}

void CCloneDialog::Clone()
{
    const QString sUrl = m_pUrl->currentText().trimmed();
    const QString sDirectory = m_pDirectory->text().trimmed();
    if ( sUrl.isEmpty() || sDirectory.isEmpty() )
    {
        QMessageBox::warning(this, windowTitle(), tr("Please enter a URL and a directory."));
        return;
    }
    // git makes the folders of the directory that do not exist. It runs in the nearest folder that exists.
    const QString sPath = QFileInfo(sDirectory).absoluteFilePath();
    QFileInfo existing(sPath);
    while ( !existing.isDir() )
    {
        existing.setFile(existing.absolutePath());
    }
    const QString sRunFolder = existing.filePath();

    const QString sBranch = m_pBranchName->text().trimmed();
    if ( m_pBranch->isChecked() && !git_util::Run(sRunFolder, {"check-ref-format", "--branch", sBranch}).m_bOk )
    {
        QMessageBox::warning(this, windowTitle(), tr("\"%1\" is not a valid branch name.").arg(sBranch));
        return;
    }
    const QString sOrigin = m_pOriginName->text().trimmed();
    if ( m_pOrigin->isChecked() && sOrigin.isEmpty() )
    {
        QMessageBox::warning(this, windowTitle(), tr("Please enter the name of the remote."));
        return;
    }

    // The order of the options is the order of TortoiseGit.
    QStringList args {"clone", "--progress"};
    if ( IsOn(*m_pRecursive) )
    {
        args << "--recurse-submodules";
    }
    if ( IsOn(*m_pBare) )
    {
        args << "--bare";
    }
    if ( IsOn(*m_pNoCheckout) )
    {
        args << "--no-checkout";
    }
    if ( m_pBranch->isChecked() )
    {
        args << "--branch" << sBranch;
    }
    if ( m_pOrigin->isChecked() )
    {
        args << "--origin" << sOrigin;
    }
    if ( m_pDepth->isChecked() )
    {
        args << "--depth" << QString::number(m_pDepthValue->value());
    }
    args << "-v" << "--" << sUrl << sPath;

    // As in TortoiseGit, the list has the last 25 URLs, the newest first.
    QSettings settings;
    QStringList history = settings.value("urlHistory").toStringList();
    history.removeAll(sUrl);
    history.prepend(sUrl);
    settings.setValue("urlHistory", history.mid(0, 25));
    settings.setValue("recursive", m_pRecursive->isChecked());

    CRunDialog runDialog(sRunFolder, {args}, *this);
    if ( runDialog.exec() == QDialog::Accepted )
    {
        accept();
    }
}
