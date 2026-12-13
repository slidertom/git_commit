#include "DiffWindow.h"

#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QStatusBar>
#include <QToolBar>

#include "DiffView.h"
#include "LineDiffBar.h"
#include "LinePainter.h"
#include "LocatorBar.h"

// Equal lines that stay visible around a change when "Collapse" hides the other equal lines, as the context of git diff.
static constexpr int CONTEXT_LINES = 3;

// Rows of the map preview.
static constexpr int PREVIEW_ROWS = 12;

static QLabel &CreateHeader(QWidget &parent, const QColor &background)
{
    QLabel &header = *new QLabel(&parent);
    // A long path must not make the window wider: the window shortens the text to the width of the label.
    header.setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    header.setAlignment(Qt::AlignCenter);
    header.setAutoFillBackground(true);
    QPalette palette = header.palette();
    palette.setColor(QPalette::Window, background);
    header.setPalette(palette);
    QFont font = header.font();
    font.setBold(true);
    header.setFont(font);
    header.setMargin(3);
    return header;
}

CDiffWindow::CDiffWindow(const QString &sTop, const QString &sLeft, const QString &sRight)
    : m_sTop(sTop)
    , m_specs{sLeft, sRight}
    , m_doc(palette())
{
    QWidget &central = *new QWidget(this);
    setCentralWidget(&central);
    m_pGrid = new QGridLayout(&central);
    m_pGrid->setContentsMargins(0, 0, 0, 0);
    m_pGrid->setSpacing(1);

    m_pLocator = new CLocatorBar(m_doc, central);
    m_pHeaders[0] = &CreateHeader(central, m_doc.m_colors.m_removed);
    m_pHeaders[1] = &CreateHeader(central, m_doc.m_colors.m_added);
    m_pHeaders[0]->installEventFilter(this);
    m_pHeaders[1]->installEventFilter(this);
    m_pVBar = new QScrollBar(Qt::Vertical, &central);
    m_pHBar = new QScrollBar(Qt::Horizontal, &central);
    m_pLineBar = new CLineDiffBar(m_doc, central);
    m_pGrid->addWidget(m_pLocator, 1, 0, 2, 1);
    m_pGrid->addWidget(m_pHeaders[0], 0, 1);
    m_pGrid->addWidget(m_pHeaders[1], 0, 2);
    for (int i = 0; i < 2; ++i)
    {
        m_pViews[i] = new CDiffView(m_doc, i, central);
        m_pViews[i]->SetSide(i);
        m_pViews[i]->setFocusPolicy(Qt::StrongFocus);
        m_pViews[i]->setMouseTracking(true);
        m_pViews[i]->setCursor(Qt::IBeamCursor);
        m_pViews[i]->installEventFilter(this);
        m_pGrid->addWidget(m_pViews[i], 1, 1 + i);
        connect(m_pViews[i], &CDiffView::pressed, this, [this](int nIndex, CTextPos pos, bool bShift)
        {
            m_doc.m_nActiveView = nIndex;
            SetCaret(pos, bShift);
        });
        connect(m_pViews[i], &CDiffView::dragged, this, [this](int, CTextPos pos) { SetCaret(pos, true); });
        connect(m_pViews[i], &CDiffView::doubleClicked, this, &CDiffWindow::OnDoubleClick);
        connect(m_pViews[i], &CDiffView::hovered, m_pLineBar, &CLineDiffBar::SetRow);
    }
    m_pGrid->addWidget(m_pVBar, 1, 3);
    m_pGrid->addWidget(m_pHBar, 2, 1, 1, 2);
    m_pGrid->addWidget(m_pLineBar, 3, 0, 1, 4);
    m_pGrid->setRowStretch(1, 1);
    m_pGrid->setColumnStretch(1, 1);
    m_pGrid->setColumnStretch(2, 1);

    // The map preview: the rows at the mouse on the locator bar, as Kommit shows them.
    QFrame &preview = *new QFrame(&central);
    preview.setFrameShape(QFrame::Box);
    preview.setAttribute(Qt::WA_TransparentForMouseEvents);
    QHBoxLayout &previewLayout = *new QHBoxLayout(&preview);
    previewLayout.setContentsMargins(1, 1, 1, 1);
    previewLayout.setSpacing(1);
    for (int i = 0; i < 2; ++i)
    {
        m_pPreviewViews[i] = new CDiffView(m_doc, -1, preview);
        m_pPreviewViews[i]->SetSide(i);
        previewLayout.addWidget(m_pPreviewViews[i]);
    }
    preview.hide();
    m_pPreview = &preview;

    connect(m_pVBar, &QScrollBar::valueChanged, this, [this](int nValue)
    {
        m_pViews[0]->SetTopRow(nValue);
        m_pViews[1]->SetTopRow(nValue);
        m_pLocator->SetVisibleRows(nValue, m_pViews[0]->VisibleRows());
    });
    connect(m_pHBar, &QScrollBar::valueChanged, this, [this](int nValue)
    {
        m_pViews[0]->SetScrollX(nValue);
        m_pViews[1]->SetScrollX(nValue);
        m_pLineBar->SetScrollX(nValue);
    });
    connect(m_pLocator, &CLocatorBar::scrollWanted, this, [this](int nRow) { SetTopRow(nRow - m_pViews[0]->VisibleRows() / 2); });
    connect(m_pLocator, &CLocatorBar::hovered, this, &CDiffWindow::ShowPreview);
    connect(m_pLocator, &CLocatorBar::left, m_pPreview, &QWidget::hide);

    for (int i = 0; i < 2; ++i)
    {
        m_pStatus[i] = new QLabel(this);
        statusBar()->addPermanentWidget(m_pStatus[i]);
    }
    CreateMenus();
    CreateFindDialog();

    resize(1300, 850);
    restoreGeometry(QSettings().value(QStringLiteral("geometry")).toByteArray());
}

QAction &CDiffWindow::AddAction(QMenu &menu, const QString &sText, const QString &sIcon, const QList<QKeySequence> &keys, const std::function<void()> &function)
{
    QAction &action = *menu.addAction(QIcon::fromTheme(sIcon), sText);
    action.setShortcuts(keys);
    connect(&action, &QAction::triggered, this, function);
    return action;
}

QAction &CDiffWindow::AddCheckAction(QMenu &menu, const QString &sText, const QString &sKey, bool bDefault, const QList<QKeySequence> &keys, const std::function<void(bool)> &function)
{
    QAction &action = *menu.addAction(sText);
    action.setShortcuts(keys);
    action.setCheckable(true);
    action.setChecked(QSettings().value(sKey, bDefault).toBool());
    connect(&action, &QAction::toggled, this, [sKey, function](bool bChecked)
    {
        QSettings().setValue(sKey, bChecked);
        function(bChecked);
    });
    return action;
}

void CDiffWindow::CreateMenus()
{
    QMenu &file = *menuBar()->addMenu(tr("&File"));
    QAction &reload = AddAction(file, tr("&Reload"), QStringLiteral("view-refresh"), {QKeySequence(Qt::Key_F5), QKeySequence(Qt::CTRL | Qt::Key_R)}, [this] { KeepPlace([this] { Load(); }); });
    file.addSeparator();
    AddAction(file, tr("&Close"), QStringLiteral("window-close"), {QKeySequence::Close}, [this] { close(); });

    QMenu &edit = *menuBar()->addMenu(tr("&Edit"));
    AddAction(edit, tr("&Copy"), QStringLiteral("edit-copy"), {QKeySequence::Copy}, [this] { QApplication::clipboard()->setText(SelectedText()); });
    AddAction(edit, tr("Select &All"), QStringLiteral("edit-select-all"), {QKeySequence::SelectAll}, [this]
    {
        if ( m_doc.m_rows.isEmpty() )
        {
            return;
        }
        SetCaret({0, 0}, false);
        SetCaret({int(m_doc.m_rows.size()) - 1, int(m_doc.Text(m_doc.m_rows.last(), ActiveSide()).size())}, true);
    });
    edit.addSeparator();
    AddAction(edit, tr("&Find..."), QStringLiteral("edit-find"), {QKeySequence::Find}, [this]
    {
        const QString sSelected = SelectedText();
        if ( !sSelected.isEmpty() && !sSelected.contains(QLatin1Char('\n')) )
        {
            m_pFindText->setText(sSelected);
        }
        m_pFindDialog->show();
        m_pFindDialog->raise();
        m_pFindDialog->activateWindow();
        m_pFindText->selectAll();
        m_pFindText->setFocus();
    });
    AddAction(edit, tr("Find &Next"), QString(), {QKeySequence(Qt::Key_F3)}, [this] { Find(true); });
    AddAction(edit, tr("Find &Previous"), QString(), {QKeySequence(Qt::SHIFT | Qt::Key_F3)}, [this] { Find(false); });
    AddAction(edit, tr("&Go to Line..."), QStringLiteral("go-jump"), {QKeySequence(Qt::CTRL | Qt::Key_G)}, [this] { GoToLine(); });
    // The context menu of the views is the Edit menu.
    for (CDiffView *pView : m_pViews)
    {
        connect(pView, &CDiffView::contextMenuWanted, &edit, [&edit](QPoint globalPos) { edit.exec(globalPos); });
    }

    QMenu &view = *menuBar()->addMenu(tr("&View"));
    m_pOnePane = &AddCheckAction(view, tr("&One-Pane View"), QStringLiteral("onePane"), false, {QKeySequence(Qt::CTRL | Qt::Key_D)}, [this](bool)
    {
        m_doc.m_nActiveView = 0;
        KeepPlace([this] { BuildRows(); });
    });
    m_pOnePane->setIcon(QIcon::fromTheme(QStringLiteral("view-split-left-right")));
    QAction &swap = AddAction(view, tr("&Switch Left and Right"), QStringLiteral("document-swap"), {QKeySequence(Qt::CTRL | Qt::Key_U)}, [this]
    {
        KeepPlace([this]
        {
            std::swap(m_specs[0], m_specs[1]);
            std::swap(m_doc.m_files[0], m_doc.m_files[1]);
            std::swap(m_doc.m_syntax[0], m_doc.m_syntax[1]);
            Compare();
        }, 1);
    });
    view.addSeparator();
    m_pCollapse = &AddCheckAction(view, tr("&Collapse Unchanged Lines"), QStringLiteral("collapse"), false, {QKeySequence(Qt::CTRL | Qt::Key_L)}, [this](bool)
    {
        m_expanded.clear();
        KeepPlace([this] { BuildRows(); });
    });
    m_pCollapse->setIcon(QIcon::fromTheme(QStringLiteral("zoom-fit-height")));
    QAction &whitespace = AddCheckAction(view, tr("Show &Whitespaces"), QStringLiteral("showWhitespace"), true, {QKeySequence(Qt::CTRL | Qt::Key_T)}, [this](bool bChecked)
    {
        m_doc.m_bShowWhitespace = bChecked;
        RepaintViews();
    });
    m_doc.m_bShowWhitespace = whitespace.isChecked();
    whitespace.setIcon(QIcon::fromTheme(QStringLiteral("format-text-symbol")));
    m_doc.m_bSyntax = AddCheckAction(view, tr("S&yntax Colours"), QStringLiteral("syntax"), true, {}, [this](bool bChecked)
    {
        m_doc.m_bSyntax = bChecked;
        RepaintViews();
    }).isChecked();
    m_pLineDiffBar = &AddCheckAction(view, tr("&Line Diff Bar"), QStringLiteral("lineDiffBar"), true, {}, [this](bool) { UpdateLayout(); });
    view.addSeparator();
    m_doc.m_bInline = AddCheckAction(view, tr("&Inline Diff"), QStringLiteral("inline"), true, {}, [this](bool bChecked)
    {
        m_doc.m_bInline = bChecked;
        RepaintViews();
    }).isChecked();
    m_options.m_bWordWise = AddCheckAction(view, tr("Inline Diff &Word-wise"), QStringLiteral("wordWise"), false, {}, [this](bool bChecked)
    {
        m_options.m_bWordWise = bChecked;
        KeepPlace([this] { Compare(); });
    }).isChecked();

    QMenu &compare = *menuBar()->addMenu(tr("&Compare"));
    QActionGroup &whitespaceGroup = *new QActionGroup(this);
    const QString whitespaceTexts[3] = {tr("Compare W&hitespaces"), tr("Ignore Whitespace &Changes"), tr("Ignore &All Whitespaces")};
    m_options.m_nWhitespace = EWhitespace(std::clamp(QSettings().value(QStringLiteral("whitespace"), 0).toInt(), 0, 2));
    for (int i = 0; i < 3; ++i)
    {
        QAction &action = *compare.addAction(whitespaceTexts[i]);
        action.setCheckable(true);
        action.setChecked(int(m_options.m_nWhitespace) == i);
        whitespaceGroup.addAction(&action);
        connect(&action, &QAction::triggered, this, [this, i]
        {
            QSettings().setValue(QStringLiteral("whitespace"), i);
            m_options.m_nWhitespace = EWhitespace(i);
            KeepPlace([this] { Compare(); });
        });
    }
    compare.addSeparator();
    m_options.m_bIgnoreEol = AddCheckAction(compare, tr("Ignore &Line Endings"), QStringLiteral("ignoreEol"), true, {}, [this](bool bChecked)
    {
        m_options.m_bIgnoreEol = bChecked;
        KeepPlace([this] { Compare(); });
    }).isChecked();
    m_options.m_bIgnoreCase = AddCheckAction(compare, tr("Ignore Ca&se Changes"), QStringLiteral("ignoreCase"), false, {}, [this](bool bChecked)
    {
        m_options.m_bIgnoreCase = bChecked;
        KeepPlace([this] { Compare(); });
    }).isChecked();

    QMenu &navigate = *menuBar()->addMenu(tr("&Navigate"));
    QAction &previous = AddAction(navigate, tr("&Previous Difference"), QStringLiteral("go-up"),
        {QKeySequence(Qt::SHIFT | Qt::Key_F7), QKeySequence(Qt::CTRL | Qt::Key_Up), QKeySequence(Qt::ALT | Qt::Key_Up)}, [this] { GoToDifference(m_doc.m_caret.m_nRow, false); });
    QAction &next = AddAction(navigate, tr("&Next Difference"), QStringLiteral("go-down"),
        {QKeySequence(Qt::Key_F7), QKeySequence(Qt::CTRL | Qt::Key_Down), QKeySequence(Qt::ALT | Qt::Key_Down)}, [this] { GoToDifference(m_doc.m_caret.m_nRow, true); });
    AddAction(navigate, tr("Previous &Inline Difference"), QStringLiteral("go-previous"), {QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Left)}, [this] { GoToInlineDifference(false); });
    AddAction(navigate, tr("Next In&line Difference"), QStringLiteral("go-next"), {QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Right)}, [this] { GoToInlineDifference(true); });

    QToolBar &toolBar = *addToolBar(tr("Main"));
    toolBar.setObjectName(QStringLiteral("main"));
    toolBar.setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toolBar.addAction(&previous);
    toolBar.addAction(&next);
    toolBar.addSeparator();
    toolBar.addAction(m_pOnePane);
    toolBar.addAction(&swap);
    toolBar.addSeparator();
    toolBar.addAction(m_pCollapse);
    toolBar.addAction(&whitespace);
    toolBar.addSeparator();
    toolBar.addAction(&reload);
}

void CDiffWindow::CreateFindDialog()
{
    m_pFindDialog = new QDialog(this);
    m_pFindDialog->setWindowTitle(tr("Find"));
    QGridLayout &layout = *new QGridLayout(m_pFindDialog);
    m_pFindText = new QLineEdit(m_pFindDialog);
    m_pMatchCase = new QCheckBox(tr("Match &case"), m_pFindDialog);
    m_pWholeWord = new QCheckBox(tr("&Whole word"), m_pFindDialog);
    QPushButton &next = *new QPushButton(tr("Find &Next"), m_pFindDialog);
    QPushButton &previous = *new QPushButton(tr("Find &Previous"), m_pFindDialog);
    QPushButton &closeButton = *new QPushButton(tr("Close"), m_pFindDialog);
    next.setDefault(true);
    layout.addWidget(new QLabel(tr("Find what:"), m_pFindDialog), 0, 0);
    layout.addWidget(m_pFindText, 0, 1);
    layout.addWidget(&next, 0, 2);
    layout.addWidget(m_pMatchCase, 1, 1);
    layout.addWidget(&previous, 1, 2);
    layout.addWidget(m_pWholeWord, 2, 1);
    layout.addWidget(&closeButton, 2, 2);
    connect(&next, &QPushButton::clicked, this, [this] { Find(true); });
    connect(&previous, &QPushButton::clicked, this, [this] { Find(false); });
    connect(&closeButton, &QPushButton::clicked, m_pFindDialog, &QDialog::hide);
}

bool CDiffWindow::Load()
{
    const CDiffFile files[2] = {diff_file::Load(m_sTop, m_specs[0]), diff_file::Load(m_sTop, m_specs[1])};
    for (const CDiffFile &file : files)
    {
        if ( file.m_bBinary )
        {
            QMessageBox::warning(this, tr("Diff"), tr("%1 is a binary file: it has no text to compare.").arg(file.m_sTitle));
            return false;
        }
    }
    m_nMaxColumns = 0;
    for (int nSide = 0; nSide < 2; ++nSide)
    {
        m_doc.m_files[nSide] = files[nSide];
        m_doc.m_syntax[nSide] = syntax_formats::Lines(files[nSide].m_lines, files[nSide].m_sPath, m_doc.m_colors.m_bDark);
        for (const QString &sLine : files[nSide].m_lines)
        {
            m_nMaxColumns = std::max(m_nMaxColumns, line_columns::Columns(sLine).last());
        }
    }
    Compare();
    return true;
}

void CDiffWindow::GoToFirstDifference()
{
    GoToDifference(-1, true);
}

void CDiffWindow::closeEvent(QCloseEvent *pEvent)
{
    QSettings().setValue(QStringLiteral("geometry"), saveGeometry());
    QMainWindow::closeEvent(pEvent);
}

bool CDiffWindow::eventFilter(QObject *pObject, QEvent *pEvent)
{
    switch ( pEvent->type() )
    {
    case QEvent::Resize:
        UpdateScrollBars();
        ElideHeaders();
        break;
    case QEvent::FocusIn:
    case QEvent::FocusOut:
        static_cast<QWidget *>(pObject)->update();
        break;
    case QEvent::Wheel:
    {
        // Ctrl and the mouse wheel scroll horizontally, as in TortoiseGitMerge.
        const QWheelEvent &wheel = static_cast<const QWheelEvent &>(*pEvent);
        const bool bHorizontal = (wheel.modifiers() & Qt::ControlModifier) != 0 || qAbs(wheel.angleDelta().x()) > qAbs(wheel.angleDelta().y());
        const QPoint delta = bHorizontal && wheel.angleDelta().x() == 0 ? QPoint(wheel.angleDelta().y(), 0) : wheel.angleDelta();
        QWheelEvent plain(wheel.position(), wheel.globalPosition(), wheel.pixelDelta(), delta, wheel.buttons(), Qt::NoModifier, wheel.phase(), wheel.inverted());
        QCoreApplication::sendEvent(bHorizontal ? m_pHBar : m_pVBar, &plain);
        return true;
    }
    case QEvent::KeyPress:
        return OnViewKey(static_cast<const QKeyEvent &>(*pEvent));
    default:
        break;
    }
    return QMainWindow::eventFilter(pObject, pEvent);
}

bool CDiffWindow::OnViewKey(const QKeyEvent &event)
{
    if ( m_doc.m_rows.isEmpty() )
    {
        return false;
    }
    const bool bShift = (event.modifiers() & Qt::ShiftModifier) != 0;
    const bool bCtrl = (event.modifiers() & Qt::ControlModifier) != 0;
    const CTextPos caret = m_doc.m_caret;
    const int nPage = m_pViews[0]->VisibleRows();
    switch ( event.key() )
    {
    case Qt::Key_Up:
        SetCaret({caret.m_nRow - 1, caret.m_nChar}, bShift);
        return true;
    case Qt::Key_Down:
        SetCaret({caret.m_nRow + 1, caret.m_nChar}, bShift);
        return true;
    case Qt::Key_PageUp:
        SetTopRow(m_pVBar->value() - nPage);
        SetCaret({caret.m_nRow - nPage, caret.m_nChar}, bShift);
        return true;
    case Qt::Key_PageDown:
        SetTopRow(m_pVBar->value() + nPage);
        SetCaret({caret.m_nRow + nPage, caret.m_nChar}, bShift);
        return true;
    case Qt::Key_Home:
        SetCaret({bCtrl ? 0 : caret.m_nRow, 0}, bShift);
        return true;
    case Qt::Key_End:
        // SetCaret limits the character to the end of the line.
        SetCaret({bCtrl ? int(m_doc.m_rows.size()) - 1 : caret.m_nRow, INT_MAX}, bShift);
        return true;
    case Qt::Key_Left:
        SetCaret({caret.m_nRow, caret.m_nChar - 1}, bShift);
        return true;
    case Qt::Key_Right:
        SetCaret({caret.m_nRow, caret.m_nChar + 1}, bShift);
        return true;
    default:
        return false;
    }
}

void CDiffWindow::Compare()
{
    m_doc.m_model = diff_model::Compare(m_doc.m_files[0], m_doc.m_files[1], m_options);
    if ( !m_doc.m_model.m_sError.isEmpty() )
    {
        QMessageBox::warning(this, tr("Diff"), m_doc.m_model.m_sError);
    }
    m_expanded.clear();
    BuildRows();
}

void CDiffWindow::BuildRows()
{
    const QList<CDiffRow> &rows = m_doc.m_model.m_rows;
    const bool bOnePane = m_pOnePane->isChecked();
    const bool bCollapse = m_pCollapse->isChecked();
    QList<CViewRow> viewRows;
    qsizetype nStart = 0;
    while ( nStart < rows.size() )
    {
        qsizetype nEnd = nStart + 1;
        while ( nEnd < rows.size() && rows[nEnd].m_nBlock == rows[nStart].m_nBlock )
        {
            ++nEnd;
        }
        if ( rows[nStart].m_nBlock >= 0 )
        {
            // The one-pane view shows the removed lines of a change block, then its added lines.
            for (int nSide = bOnePane ? 0 : -1; nSide < (bOnePane ? 2 : 0); ++nSide)
            {
                for (qsizetype k = nStart; k < nEnd; ++k)
                {
                    if ( !bOnePane || rows[k].m_nLine[nSide] >= 0 )
                    {
                        viewRows << CViewRow{int(k), nSide};
                    }
                }
            }
        }
        else
        {
            // Equal lines: the one-pane view shows them with the line numbers of the right file.
            const int nSide = bOnePane ? 1 : -1;
            const qsizetype nTop = nStart == 0 ? 0 : CONTEXT_LINES;
            const qsizetype nBottom = nEnd == rows.size() ? 0 : CONTEXT_LINES;
            const qsizetype nHidden = nEnd - nStart - nTop - nBottom;
            // A marker for one line only takes the place of that line.
            const bool bHide = bCollapse && nHidden > 1 && !m_expanded.contains(int(nStart));
            for (qsizetype k = nStart; k < nEnd; ++k)
            {
                if ( bHide && k == nStart + nTop )
                {
                    viewRows << CViewRow{int(k), nSide, int(nHidden), int(nStart)};
                    k += nHidden - 1;
                    continue;
                }
                viewRows << CViewRow{int(k), nSide};
            }
        }
        nStart = nEnd;
    }
    m_doc.m_rows = viewRows;

    const int nLastRow = std::max(0, int(viewRows.size()) - 1);
    m_doc.m_anchor.m_nRow = std::min(m_doc.m_anchor.m_nRow, nLastRow);
    m_doc.m_caret.m_nRow = std::min(m_doc.m_caret.m_nRow, nLastRow);
    UpdateLayout();
}

void CDiffWindow::UpdateLayout()
{
    const bool bOnePane = m_pOnePane->isChecked();
    m_pViews[0]->SetSide(bOnePane ? -1 : 0);
    m_pPreviewViews[0]->SetSide(bOnePane ? -1 : 0);
    m_pViews[1]->setVisible(!bOnePane);
    m_pHeaders[1]->setVisible(!bOnePane);
    m_pPreviewViews[1]->setVisible(!bOnePane);
    m_pGrid->setColumnStretch(2, bOnePane ? 0 : 1);
    m_pLocator->SetColumns(bOnePane ? 1 : 2);
    m_pLineBar->setVisible(m_pLineDiffBar->isChecked() && !bOnePane);

    const CDiffFile &left = m_doc.m_files[0];
    const CDiffFile &right = m_doc.m_files[1];
    m_pHeaders[0]->setToolTip(bOnePane ? left.m_sTitle + QStringLiteral(" - ") + right.m_sTitle : left.m_sTitle);
    m_pHeaders[1]->setToolTip(right.m_sTitle);
    ElideHeaders();
    m_pStatus[0]->setText(tr("Left View: %1  %2  Tab %3  - %4").arg(left.m_sEncoding, diff_file::EolText(left)).arg(TAB_SIZE).arg(m_doc.m_model.m_nRemoved));
    m_pStatus[1]->setText(tr("Right View: %1  %2  Tab %3  + %4").arg(right.m_sEncoding, diff_file::EolText(right)).arg(TAB_SIZE).arg(m_doc.m_model.m_nAdded));
    setWindowTitle(tr("%1 - Diff").arg(right.m_sTitle));
    UpdateScrollBars();
    RepaintViews();
}

void CDiffWindow::ElideHeaders()
{
    // The tooltip has the full title. The label shortens it at its start: the revision at the end stays visible.
    for (QLabel *pHeader : m_pHeaders)
    {
        pHeader->setText(pHeader->fontMetrics().elidedText(pHeader->toolTip(), Qt::ElideLeft, pHeader->contentsRect().width()));
    }
}

void CDiffWindow::UpdateScrollBars()
{
    const int nVisible = m_pViews[0]->VisibleRows();
    m_pVBar->setRange(0, std::max(0, int(m_doc.m_rows.size()) - nVisible));
    m_pVBar->setPageStep(nVisible);
    const double dChar = m_doc.CharWidth();
    const int nTextWidth = m_pViews[0]->TextWidth();
    // One column more than the longest line for the line end mark.
    m_pHBar->setRange(0, std::max(0, int((m_nMaxColumns + 2) * dChar) - nTextWidth));
    m_pHBar->setPageStep(nTextWidth);
    m_pHBar->setSingleStep(int(3 * dChar));
    m_pLocator->SetVisibleRows(m_pVBar->value(), nVisible);
}

void CDiffWindow::SetTopRow(int nRow)
{
    m_pVBar->setValue(nRow);
}

void CDiffWindow::ShowRow(int nRow)
{
    const int nTop = m_pVBar->value();
    const int nVisible = m_pViews[0]->VisibleRows();
    if ( nRow < nTop )
    {
        SetTopRow(nRow);
    }
    else if ( nRow >= nTop + nVisible )
    {
        SetTopRow(nRow - nVisible + 1);
    }
}

int CDiffWindow::LineAt(int nRow, int nSide) const
{
    for (qsizetype i = nRow; i < m_doc.m_rows.size(); ++i)
    {
        const int nLine = m_doc.m_model.m_rows[m_doc.m_rows[i].m_nRow].m_nLine[nSide];
        if ( nLine >= 0 )
        {
            return nLine;
        }
    }
    return int(m_doc.m_files[nSide].m_lines.size());
}

int CDiffWindow::RowOfLine(int nSide, int nLine) const
{
    for (qsizetype i = 0; i < m_doc.m_rows.size(); ++i)
    {
        const CViewRow &row = m_doc.m_rows[i];
        // The last model row of a marker has the last collapsed line.
        if ( m_doc.m_model.m_rows[row.m_nRow + std::max(0, row.m_nHidden - 1)].m_nLine[nSide] >= nLine )
        {
            return int(i);
        }
    }
    return std::max(0, int(m_doc.m_rows.size()) - 1);
}

void CDiffWindow::KeepPlace(const std::function<void()> &change, int nNewSide)
{
    const int nTopLine = LineAt(m_pVBar->value(), 0);
    const int nCaretLine = LineAt(m_doc.m_caret.m_nRow, 0);
    change();
    const int nCaretRow = RowOfLine(nNewSide, nCaretLine);
    m_doc.m_anchor = m_doc.m_caret = CTextPos{nCaretRow, 0};
    m_pLineBar->SetRow(nCaretRow);
    SetTopRow(RowOfLine(nNewSide, nTopLine));
    RepaintViews();
}

int CDiffWindow::ShowModelRow(int nModelRow, int nSide)
{
    for (;;)
    {
        bool bExpanded = false;
        for (qsizetype i = 0; i < m_doc.m_rows.size() && !bExpanded; ++i)
        {
            const CViewRow &row = m_doc.m_rows[i];
            if ( row.m_nHidden > 0 )
            {
                if ( row.m_nRow <= nModelRow && nModelRow < row.m_nRow + row.m_nHidden )
                {
                    m_expanded.insert(row.m_nRun);
                    BuildRows();
                    bExpanded = true;
                }
                continue;
            }
            if ( row.m_nRow == nModelRow && (row.m_nSide < 0 || row.m_nSide == nSide || m_doc.m_model.m_rows[nModelRow].m_nBlock < 0) )
            {
                return int(i);
            }
        }
        if ( !bExpanded )
        {
            return 0;
        }
    }
}

int CDiffWindow::ActiveSide() const
{
    return m_pOnePane->isChecked() ? -1 : m_doc.m_nActiveView;
}

void CDiffWindow::SetCaret(CTextPos pos, bool bExtend)
{
    if ( m_doc.m_rows.isEmpty() )
    {
        return;
    }
    pos.m_nRow = std::clamp(pos.m_nRow, 0, int(m_doc.m_rows.size()) - 1);
    pos.m_nChar = std::clamp(pos.m_nChar, 0, int(m_doc.Text(m_doc.m_rows[pos.m_nRow], ActiveSide()).size()));
    m_doc.m_caret = pos;
    if ( !bExtend )
    {
        m_doc.m_anchor = pos;
    }
    ShowRow(pos.m_nRow);
    m_pLineBar->SetRow(pos.m_nRow);
    RepaintViews();
}

void CDiffWindow::Select(int nRow, const CTextRange &range)
{
    SetCaret({nRow, range.m_nStart}, false);
    SetCaret({nRow, range.m_nStart + range.m_nLength}, true);
}

void CDiffWindow::RepaintViews()
{
    m_pViews[0]->update();
    m_pViews[1]->update();
    m_pLineBar->update();
    m_pLocator->update();
}

void CDiffWindow::GoToDifference(int nFromRow, bool bNext)
{
    // The first rows of the change blocks.
    QList<int> starts;
    int nPreviousBlock = -1;
    for (qsizetype i = 0; i < m_doc.m_rows.size(); ++i)
    {
        const CViewRow &row = m_doc.m_rows[i];
        const int nBlock = row.m_nHidden > 0 ? -1 : m_doc.m_model.m_rows[row.m_nRow].m_nBlock;
        if ( nBlock >= 0 && nBlock != nPreviousBlock )
        {
            starts << int(i);
        }
        nPreviousBlock = nBlock;
    }
    // The first start after nFromRow, or the last start before it.
    int nTarget = -1;
    for (const int nStart : starts)
    {
        if ( bNext ? nStart > nFromRow : nStart < nFromRow )
        {
            nTarget = nStart;
            if ( bNext )
            {
                break;
            }
        }
    }
    if ( nTarget < 0 )
    {
        statusBar()->showMessage(bNext ? tr("No next difference") : tr("No previous difference"), 3000);
        return;
    }
    SetCaret({nTarget, 0}, false);
    SetTopRow(nTarget - m_pViews[0]->VisibleRows() / 4);
}

void CDiffWindow::GoToInlineDifference(bool bNext)
{
    // The one-pane view has no inline diff, as in TortoiseGitMerge.
    if ( m_pOnePane->isChecked() || !m_doc.m_bInline )
    {
        return;
    }
    const int nSide = m_doc.m_nActiveView;
    const auto [first, last] = m_doc.Selection();
    const int nRows = int(m_doc.m_rows.size());
    for (int nRow = bNext ? last.m_nRow : first.m_nRow; bNext ? nRow < nRows : nRow >= 0; nRow += bNext ? 1 : -1)
    {
        const CViewRow &viewRow = m_doc.m_rows[nRow];
        if ( viewRow.m_nHidden > 0 )
        {
            continue;
        }
        const CDiffRow &row = m_doc.m_model.m_rows[viewRow.m_nRow];
        if ( !row.m_bInline )
        {
            continue;
        }
        const QList<CTextRange> &ranges = row.m_inline[nSide];
        for (qsizetype k = 0; k < ranges.size(); ++k)
        {
            const CTextRange &range = ranges[bNext ? k : ranges.size() - 1 - k];
            if ( bNext ? (nRow > last.m_nRow || range.m_nStart >= last.m_nChar) : (nRow < first.m_nRow || range.m_nStart < first.m_nChar) )
            {
                Select(nRow, range);
                return;
            }
        }
    }
    statusBar()->showMessage(bNext ? tr("No next inline difference") : tr("No previous inline difference"), 3000);
}

qsizetype CDiffWindow::FindIn(const QString &sText, qsizetype nFrom, bool bForward) const
{
    const QString sFind = m_pFindText->text();
    const Qt::CaseSensitivity nCase = m_pMatchCase->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
    qsizetype nPos = bForward ? sText.indexOf(sFind, nFrom, nCase) : sText.lastIndexOf(sFind, nFrom, nCase);
    while ( nPos >= 0 )
    {
        if ( !m_pWholeWord->isChecked() || diff_text::IsWholeWord(sText, nPos, sFind.size()) )
        {
            return nPos;
        }
        nPos = bForward ? sText.indexOf(sFind, nPos + 1, nCase) : (nPos > 0 ? sText.lastIndexOf(sFind, nPos - 1, nCase) : -1);
    }
    return -1;
}

void CDiffWindow::Find(bool bNext)
{
    const QString sFind = m_pFindText->text();
    if ( sFind.isEmpty() || m_doc.m_rows.isEmpty() )
    {
        return;
    }
    const int nSide = ActiveSide();
    const auto [first, last] = m_doc.Selection();
    const int nRows = int(m_doc.m_rows.size());
    const CTextPos start = bNext ? last : first;
    // All rows from the selection, and at the end the row of the selection again from its other end.
    for (int k = 0; k <= nRows; ++k)
    {
        const int nRow = bNext ? (start.m_nRow + k) % nRows : (start.m_nRow - k + nRows) % nRows;
        const CViewRow &viewRow = m_doc.m_rows[nRow];
        if ( viewRow.m_nHidden > 0 )
        {
            // A collapsed line with the text: expand its run, then find again.
            const int nFileSide = m_doc.Side(viewRow, nSide);
            for (int nModelRow = viewRow.m_nRow; nModelRow < viewRow.m_nRow + viewRow.m_nHidden; ++nModelRow)
            {
                const int nLine = m_doc.m_model.m_rows[nModelRow].m_nLine[nFileSide];
                if ( FindIn(m_doc.m_files[nFileSide].m_lines[nLine], 0, true) >= 0 )
                {
                    m_expanded.insert(viewRow.m_nRun);
                    KeepPlace([this] { BuildRows(); });
                    Find(bNext);
                    return;
                }
            }
            continue;
        }
        const QString sText = m_doc.Text(viewRow, nSide);
        qsizetype nPos = -1;
        if ( bNext )
        {
            nPos = FindIn(sText, k == 0 ? start.m_nChar : 0, true);
        }
        else if ( k > 0 || start.m_nChar > 0 )
        {
            nPos = FindIn(sText, k == 0 ? start.m_nChar - 1 : -1, false);
        }
        if ( nPos >= 0 )
        {
            Select(nRow, {int(nPos), int(sFind.size())});
            return;
        }
    }
    statusBar()->showMessage(tr("\"%1\" was not found").arg(sFind), 3000);
}

void CDiffWindow::GoToLine()
{
    // The one-pane view shows the line numbers of the right file for the equal lines.
    const int nSide = m_pOnePane->isChecked() ? 1 : m_doc.m_nActiveView;
    const int nCount = int(m_doc.m_files[nSide].m_lines.size());
    if ( nCount == 0 )
    {
        return;
    }
    const int nCaretLine = m_doc.Line(m_doc.m_rows[m_doc.m_caret.m_nRow], nSide);
    bool bOk = false;
    const int nLine = QInputDialog::getInt(this, tr("Go to Line"), tr("Line number:"), std::max(nCaretLine, 0) + 1, 1, nCount, 1, &bOk);
    if ( !bOk )
    {
        return;
    }
    const auto found = std::find_if(m_doc.m_model.m_rows.cbegin(), m_doc.m_model.m_rows.cend(), [nSide, nLine](const CDiffRow &row) { return row.m_nLine[nSide] >= nLine - 1; });
    const int nRow = ShowModelRow(int(found - m_doc.m_model.m_rows.cbegin()), nSide);
    SetCaret({nRow, 0}, false);
    SetTopRow(nRow - m_pViews[0]->VisibleRows() / 4);
}

QString CDiffWindow::SelectedText() const
{
    const auto [first, last] = m_doc.Selection();
    QStringList lines;
    for (int nRow = first.m_nRow; nRow <= last.m_nRow && nRow < m_doc.m_rows.size(); ++nRow)
    {
        const CViewRow &row = m_doc.m_rows[nRow];
        if ( m_doc.Line(row, ActiveSide()) < 0 )
        {
            continue;
        }
        const QString sText = m_doc.Text(row, ActiveSide());
        const qsizetype nStart = nRow == first.m_nRow ? first.m_nChar : 0;
        const qsizetype nEnd = nRow == last.m_nRow ? last.m_nChar : sText.size();
        lines << sText.mid(nStart, nEnd - nStart);
    }
    return lines.join(QLatin1Char('\n'));
}

void CDiffWindow::OnDoubleClick(int nIndex, CTextPos pos)
{
    if ( m_doc.m_rows.isEmpty() )
    {
        return;
    }
    const CViewRow &row = m_doc.m_rows[pos.m_nRow];
    // A double-click on the marker of collapsed lines shows them again.
    if ( row.m_nHidden > 0 )
    {
        m_expanded.insert(row.m_nRun);
        KeepPlace([this] { BuildRows(); });
        return;
    }
    m_doc.m_nActiveView = nIndex;
    const QString sText = m_doc.Text(row, ActiveSide());
    int nStart = pos.m_nChar;
    int nEnd = pos.m_nChar;
    while ( nStart > 0 && diff_text::IsWordChar(sText[nStart - 1]) )
    {
        --nStart;
    }
    while ( nEnd < sText.size() && diff_text::IsWordChar(sText[nEnd]) )
    {
        ++nEnd;
    }
    // TortoiseGitMerge marks all places of the word in both views.
    m_doc.m_sMarkWord = sText.mid(nStart, nEnd - nStart);
    Select(pos.m_nRow, {nStart, nEnd - nStart});
}

void CDiffWindow::ShowPreview(int nRow, int nY)
{
    const int nRowHeight = int(m_doc.RowHeight());
    const int nHeight = PREVIEW_ROWS * nRowHeight + 2;
    const QRect locator = m_pLocator->geometry();
    const int nLeft = locator.right() + 1;
    const int nWidth = m_pVBar->geometry().right() - nLeft;
    const int nTop = std::clamp(locator.top() + nY - nHeight / 2, 0, std::max(0, centralWidget()->height() - nHeight));
    m_pPreviewViews[0]->SetTopRow(std::max(0, nRow - PREVIEW_ROWS / 2));
    m_pPreviewViews[1]->SetTopRow(std::max(0, nRow - PREVIEW_ROWS / 2));
    m_pPreview->setGeometry(nLeft, nTop, nWidth, nHeight);
    m_pPreview->show();
    m_pPreview->raise();
}
